/**
 * @file idf_static_files.cpp
 * @brief Static file serving implementation
 */

#include "idf_static_files.h"
#include "idf_http_server.h"

#include <esp_log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "embedded_ui.h"
#include "filesystem.h"
#include "tilt/tiltHydrometer.h"

static const char *TAG = "idf_static";

// Content type mappings
typedef struct {
    const char *extension;
    const char *content_type;
} content_type_map_t;

static const content_type_map_t content_types[] = {
    {".htm", "text/html"},
    {".html", "text/html"},
    {".css", "text/css"},
    {".js", "application/javascript"},
    {".json", "application/json"},
    {".png", "image/png"},
    {".gif", "image/gif"},
    {".jpg", "image/jpeg"},
    {".jpeg", "image/jpeg"},
    {".ico", "image/x-icon"},
    {".svg", "image/svg+xml"},
    {".xml", "text/xml"},
    {".pdf", "application/pdf"},
    {".zip", "application/zip"},
    {".gz", "application/gzip"},
    {".woff", "font/woff"},
    {".woff2", "font/woff2"},
    {".ttf", "font/ttf"},
    {NULL, NULL}
};

const char *idf_static_get_content_type(const char *filename) {
    if (filename == NULL) {
        return "text/plain";
    }

    // Find the last dot in the filename
    const char *dot = strrchr(filename, '.');
    if (dot == NULL) {
        return "text/plain";
    }

    // Search content type mappings
    for (int i = 0; content_types[i].extension != NULL; i++) {
        if (strcasecmp(dot, content_types[i].extension) == 0) {
            return content_types[i].content_type;
        }
    }

    return "text/plain";
}

/**
 * @brief Check if a file exists in the filesystem
 */
static bool file_exists(const char *path) {
    struct stat st;
    return (stat(path, &st) == 0);
}

/**
 * @brief Apply the headers every static response carries.
 *
 * Content type comes from the logical path, never from a .gz suffix -- a
 * gzipped index.js is still application/javascript, it is only transferred
 * compressed.
 */
static void set_static_headers(httpd_req_t *req, const char *file_path, bool gzipped) {
    httpd_resp_set_type(req, idf_static_get_content_type(file_path));

    if (gzipped) {
        httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    }

    // ESP-IDF keeps the header pointer until the response is sent.
    httpd_resp_set_hdr(req, "Cache-Control",
                       strncmp(file_path, "conf/", 5) == 0 ? "no-store" : STATIC_CACHE_CONTROL);
}

/**
 * @brief Serve an asset compiled into the firmware image, if we have one.
 *
 * Checked before LittleFS on purpose. The embedded copy is the one that shipped
 * with this firmware; a LittleFS partition left over from an earlier install
 * holds the UI that matched the *previous* firmware. Letting the filesystem win
 * would reintroduce exactly the skew that embedding the UI exists to remove --
 * every OTA update would keep serving the old pages until someone remembered to
 * flash a filesystem image too.
 *
 * @return true if the response was sent.
 */
static bool serve_embedded(httpd_req_t *req, const char *file_path) {
    for (size_t i = 0; i < tb_embedded_assets_count; i++) {
        const embedded_asset_t *asset = &tb_embedded_assets[i];
        if (strcmp(file_path, asset->path) != 0) {
            continue;
        }

        const size_t len = (size_t)(asset->end - asset->start);
        set_static_headers(req, file_path, asset->gzipped);

        // Sent in one call rather than streamed: the bytes live in memory-mapped
        // flash, so there is no buffer to fill and nothing to read incrementally.
        esp_err_t err = httpd_resp_send(req, (const char *)asset->start, len);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to send embedded asset %s: %s",
                     file_path, esp_err_to_name(err));
        } else {
            ESP_LOGD(TAG, "Served %u embedded bytes for %s", (unsigned)len, file_path);
        }
        return true;
    }

    return false;
}

esp_err_t idf_static_serve_file(httpd_req_t *req, const char *file_path) {
    char full_path[STATIC_MAX_PATH_LEN];
    char gz_path[STATIC_MAX_PATH_LEN + 4]; // +4 for ".gz" suffix
    bool use_gzip = false;

    if (serve_embedded(req, file_path)) {
        return ESP_OK;
    }

    // Fall through to LittleFS for anything the firmware does not carry:
    // data/conf/, the esp_wifi_config UI under wifiui/, and files a user has
    // uploaded to the device.

    // Build full filesystem path
    snprintf(full_path, sizeof(full_path), "%s/%s", FILESYSTEM_PREFIX, file_path);
    snprintf(gz_path, sizeof(gz_path), "%s.gz", full_path);

    ESP_LOGD(TAG, "Serving file: %s", full_path);

    // Check for gzipped version first
    if (file_exists(gz_path)) {
        use_gzip = true;
        strncpy(full_path, gz_path, sizeof(full_path) - 1);
        full_path[sizeof(full_path) - 1] = '\0';
        ESP_LOGD(TAG, "Using gzipped version: %s", full_path);
    } else if (!file_exists(full_path)) {
        ESP_LOGD(TAG, "File not found: %s", full_path);
        return ESP_FAIL;
    }

    // Open file
    FILE *file = fopen(full_path, "r");
    if (file == NULL) {
        ESP_LOGE(TAG, "Failed to open file: %s", full_path);
        return ESP_FAIL;
    }

    // Get file size
    fseek(file, 0, SEEK_END);
    size_t file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    set_static_headers(req, file_path, use_gzip);

    // Stream file in chunks
    char *chunk = (char *)malloc(STATIC_FILE_CHUNK_SIZE);
    if (chunk == NULL) {
        fclose(file);
        ESP_LOGE(TAG, "Failed to allocate chunk buffer");
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory error");
    }

    size_t bytes_sent = 0;
    while (bytes_sent < file_size) {
        size_t to_read = (file_size - bytes_sent < STATIC_FILE_CHUNK_SIZE) ?
                         (file_size - bytes_sent) : STATIC_FILE_CHUNK_SIZE;

        size_t read = fread(chunk, 1, to_read, file);
        if (read == 0) {
            break;
        }

        esp_err_t err = httpd_resp_send_chunk(req, chunk, read);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to send chunk");
            free(chunk);
            fclose(file);
            return err;
        }

        bytes_sent += read;
    }

    // Send empty chunk to signal end
    httpd_resp_send_chunk(req, NULL, 0);

    free(chunk);
    fclose(file);

    ESP_LOGD(TAG, "Served %d bytes for %s", bytes_sent, file_path);
    return ESP_OK;
}

// Vue accepts /calibrate/:color with or without a trailing slash. Only
// match a complete color name so missing assets still give a real 404.
static bool is_calibration_route(const char *path) {
    constexpr char prefix[] = "calibrate/";
    if (strncmp(path, prefix, sizeof(prefix) - 1) != 0) {
        return false;
    }
    const char *color = path + sizeof(prefix) - 1;
    size_t len = strcspn(color, "?");
    if (len && color[len - 1] == '/') {
        --len;
    }
    for (int i = 0; i < TILT_COLORS; ++i) {
        if (strlen(api_color_names[i]) == len && strncasecmp(color, api_color_names[i], len) == 0) {
            return true;
        }
    }
    return false;
}

esp_err_t idf_static_handler(httpd_req_t *req) {
    const char *uri = req->uri;

    // Skip leading slash
    if (uri[0] == '/') {
        uri++;
    }

    if (is_calibration_route(uri)) {
        return idf_static_spa_handler(req);
    }

    // Default to index.html for root
    if (strlen(uri) == 0 || strcmp(uri, "") == 0) {
        uri = "index.html";
    }

    // Try to serve the file
    esp_err_t ret = idf_static_serve_file(req, uri);
    if (ret != ESP_OK) {
        // The first point added for a color creates its file.
        if (strncmp(uri, "conf/", 5) == 0) {
            httpd_resp_set_hdr(req, "Cache-Control", "no-store");
        }
        return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File not found");
    }

    return ESP_OK;
}

esp_err_t idf_static_spa_handler(httpd_req_t *req) {
    // Always serve index.html for SPA routes
    return idf_static_serve_file(req, "index.html");
}

esp_err_t idf_static_not_found_handler(httpd_req_t *req) {
    const char *uri = req->uri;

    // Skip leading slash
    if (uri[0] == '/') {
        uri++;
    }

    // Try to serve the file
    if (idf_static_serve_file(req, uri) == ESP_OK) {
        return ESP_OK;
    }

    // File not found, return 404
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_status(req, "404 Not Found");
    return httpd_resp_sendstr(req, "Not Found");
}

/**
 * @brief Handler for explicit 404 page request
 */
static esp_err_t idf_static_404_page_handler(httpd_req_t *req) {
    return idf_static_serve_file(req, "404.htm");
}

esp_err_t idf_static_register_handlers(void) {
    // Register root handler
    httpd_uri_t root_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = idf_static_spa_handler,
        .user_ctx = NULL
    };
    esp_err_t ret = idf_httpd_register_uri(&root_uri);
    if (ret != ESP_OK) {
        return ret;
    }

    // Register index.html explicitly
    httpd_uri_t index_uri = {
        .uri = "/index.html",
        .method = HTTP_GET,
        .handler = idf_static_spa_handler,
        .user_ctx = NULL
    };
    ret = idf_httpd_register_uri(&index_uri);
    if (ret != ESP_OK) {
        return ret;
    }

    // Register 404 page
    httpd_uri_t notfound_uri = {
        .uri = "/404/",
        .method = HTTP_GET,
        .handler = idf_static_404_page_handler,
        .user_ctx = NULL
    };
    idf_httpd_register_uri(&notfound_uri);

    size_t embedded_bytes = 0;
    for (size_t i = 0; i < tb_embedded_assets_count; i++) {
        embedded_bytes += (size_t)(tb_embedded_assets[i].end - tb_embedded_assets[i].start);
    }
    ESP_LOGI(TAG, "Registered static file handlers (%u assets embedded, %u bytes)",
             (unsigned)tb_embedded_assets_count, (unsigned)embedded_bytes);
    return ESP_OK;
}

esp_err_t idf_static_register_catchall(void) {
    // Register wildcard catch-all handler for static files
    // This MUST be called LAST after all other handlers are registered
    // so that specific routes take precedence
    httpd_uri_t catchall_uri = {
        .uri = "/*",
        .method = HTTP_GET,
        .handler = idf_static_handler,
        .user_ctx = NULL
    };
    esp_err_t ret = idf_httpd_register_uri(&catchall_uri);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register catch-all handler: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Registered static file catch-all handler");
    return ESP_OK;
}

esp_err_t idf_static_register_spa_routes(void) {
    // Vue.js routes that should all serve index.html
    static const char *vue_routes[] = {
        "/config/",
        "/config/tiltbridge/",
        "/target/",
        "/target/fermentrack/",
        "/target/legacy_fermentrack/",
        "/target/gsheets/",
        "/target/brewersfriend/",
        "/target/brewfather/",
        "/target/grainfather/",
        "/target/brewstatus/",
        "/target/taplistio/",
        "/target/mqtt/",
        "/target/generic/",
        "/target/influxdb/",
        "/help/",
        "/about/",
        NULL
    };

    for (int i = 0; vue_routes[i] != NULL; i++) {
        httpd_uri_t uri = {
            .uri = vue_routes[i],
            .method = HTTP_GET,
            .handler = idf_static_spa_handler,
            .user_ctx = NULL
        };
        esp_err_t ret = idf_httpd_register_uri(&uri);
        if (ret != ESP_OK && ret != ESP_ERR_HTTPD_HANDLER_EXISTS) {
            ESP_LOGW(TAG, "Failed to register SPA route %s: %s", vue_routes[i], esp_err_to_name(ret));
        }
    }

    ESP_LOGI(TAG, "Registered SPA routes");
    return ESP_OK;
}
