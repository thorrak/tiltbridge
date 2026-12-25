#include "http_calibration.h"
#include <ArduinoJson.h>
#include <thorlog.h>
#include <cmath>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "filesystem.h"
#include "jsonconfig.h"
#include "tilt/tiltHydrometer.h"
#include "JsonKeys.h"

// Buffer size for JSON file operations
#define JSON_FILE_BUFFER_SIZE 2048

/**
 * @brief Read file contents into a dynamically allocated buffer
 * @param filename Path to file
 * @param out_size Output parameter for file size
 * @return Allocated buffer (caller must free) or NULL on error
 */
static char* read_file_to_buffer(const char* filename, size_t* out_size) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        return NULL;
    }

    // Get file size
    fseek(file, 0, SEEK_END);
    size_t size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (size == 0 || size > JSON_FILE_BUFFER_SIZE) {
        fclose(file);
        return NULL;
    }

    // Allocate buffer
    char* buffer = (char*)malloc(size + 1);
    if (!buffer) {
        fclose(file);
        return NULL;
    }

    // Read file
    size_t read = fread(buffer, 1, size, file);
    fclose(file);

    if (read != size) {
        free(buffer);
        return NULL;
    }

    buffer[size] = '\0';
    if (out_size) {
        *out_size = size;
    }
    return buffer;
}

/**
 * @brief Write JSON document to file via buffer
 * @param filename Path to file
 * @param doc JSON document to write
 * @return true on success
 */
static bool write_json_to_file(const char* filename, JsonDocument& doc) {
    // Measure required size
    size_t json_size = measureJson(doc);
    if (json_size == 0 || json_size > JSON_FILE_BUFFER_SIZE) {
        return false;
    }

    // Allocate buffer
    char* buffer = (char*)malloc(json_size + 1);
    if (!buffer) {
        return false;
    }

    // Serialize to buffer
    serializeJson(doc, buffer, json_size + 1);

    // Write to file
    FILE *file = fopen(filename, "w");
    if (!file) {
        free(buffer);
        return false;
    }

    size_t written = fwrite(buffer, 1, json_size, file);
    // LittleFS can defer writes until close, so a full filesystem may only show up here
    bool closed = (fclose(file) == 0);
    free(buffer);

    return closed && written == json_size;
}

/**
 * @brief Read JSON document from file via buffer
 * @param filename Path to file
 * @param doc JSON document to populate
 * @return DeserializationError
 */
static DeserializationError read_json_from_file(const char* filename, JsonDocument& doc) {
    size_t size;
    char* buffer = read_file_to_buffer(filename, &size);
    if (!buffer) {
        return DeserializationError::EmptyInput;
    }

    DeserializationError error = deserializeJson(doc, buffer);
    free(buffer);
    return error;
}

// Function to handle calibration data points via POST
bool processCalibrationDataPoint(const JsonDocument& json, bool triggerUpstreamUpdate) {
    // Extract required fields
    if (!json["color"].is<uint8_t>() || !json["rawGravity"].is<double>() || !json["actualGravity"].is<double>()) {
        Log.error("Error: Missing required calibration data fields.\r\n");
        return false;
    }

    uint8_t color = json["color"].as<uint8_t>();

    // Validate color
    if (color >= TILT_COLORS) {
        Log.error("Error: Invalid Tilt color: %d.\r\n", color);
        return false;
    }

    double rawGravity = json["rawGravity"].as<double>();
    double actualGravity = json["actualGravity"].as<double>();

    // Create filename for calibration data
    char filename[64];
    snprintf(filename, sizeof(filename), "%s/%d-cal.json", CONFIG_DIR, color);

    // Load existing calibration data or create new document
    JsonDocument calDoc;
    JsonArray dataPoints;

    if (filesystem_exists(filename)) {
        // Load existing file
        DeserializationError error = read_json_from_file(filename, calDoc);
        if (error) {
            Log.error("Error: Failed to parse existing calibration file: %s\r\n", error.c_str());
            // Create new document if parsing fails
            dataPoints = calDoc.to<JsonArray>();
        } else {
            dataPoints = calDoc.as<JsonArray>();
        }
    } else {
        // Create new document
        dataPoints = calDoc.to<JsonArray>();
    }

    // Add new calibration point as array [rawGravity, actualGravity]
    JsonArray newPoint = dataPoints.add<JsonArray>();
    newPoint.add(rawGravity);
    newPoint.add(actualGravity);

    // Save to file
    if (!write_json_to_file(filename, calDoc)) {
        Log.error("Error: Failed to write calibration file.\r\n");
        return false;
    }

    Log.notice("Calibration point saved: color=%d, raw=%.3f, actual=%.3f\r\n",
               color, rawGravity, actualGravity);

    return true;
}

// Function to handle polynomial coefficients via PUT/PATCH
bool processCalibrationCoefficients(const JsonDocument& json, bool triggerUpstreamUpdate) {
    // Extract required fields
    if (!json["color"].is<uint8_t>()) {
        Log.error("Error: Missing color field for calibration coefficients.\r\n");
        return false;
    }

    uint8_t color = json["color"].as<uint8_t>();

    // Validate color
    if (color >= TILT_COLORS) {
        Log.error("Error: Invalid Tilt color: %d.\r\n", color);
        return false;
    }

    // Update coefficients if provided
    bool updated = false;

    if (json["x0"].is<double>()) {
        config.tilt_calibration[color].x0 = json["x0"].as<double>();
        updated = true;
        Log.notice("Updated x0 for color %d: %.6f\r\n", color, config.tilt_calibration[color].x0);
    }

    if (json["x1"].is<double>()) {
        config.tilt_calibration[color].x1 = json["x1"].as<double>();
        updated = true;
        Log.notice("Updated x1 for color %d: %.6f\r\n", color, config.tilt_calibration[color].x1);
    }

    if (json["x2"].is<double>()) {
        config.tilt_calibration[color].x2 = json["x2"].as<double>();
        updated = true;
        Log.notice("Updated x2 for color %d: %.6f\r\n", color, config.tilt_calibration[color].x2);
    }

    if (updated) {
        // Save configuration
        if (!config.save()) {
            Log.error("Error: Unable to save calibration coefficients.\r\n");
            return false;
        }

        Log.notice("Calibration coefficients saved for color %d\r\n", color);
    }

    return true;
}

static bool is_finite_number(JsonVariantConst value) {
    return value.is<double>() && std::isfinite(value.as<double>());
}

// Function to replace a color's equation and points together, via PUT. Nothing is changed unless the whole
// request is valid, and the existing calibration is kept if the new one cannot be saved.
bool processCalibrationReplace(const JsonDocument& json, bool triggerUpstreamUpdate) {
    if (!json["color"].is<uint8_t>() || json["color"].as<uint8_t>() >= TILT_COLORS) {
        Log.error("Error: Missing or invalid color for calibration replacement.\r\n");
        return false;
    }
    const uint8_t color = json["color"].as<uint8_t>();

    JsonVariantConst coefficients = json["coefficients"];
    if (!is_finite_number(coefficients["x0"]) || !is_finite_number(coefficients["x1"]) ||
        !is_finite_number(coefficients["x2"])) {
        Log.error("Error: Missing or invalid coefficients for calibration replacement.\r\n");
        return false;
    }

    if (!json["points"].is<JsonArrayConst>()) {
        Log.error("Error: Missing points for calibration replacement.\r\n");
        return false;
    }

    JsonDocument calDoc;
    JsonArray dataPoints = calDoc.to<JsonArray>();
    for (JsonVariantConst point : json["points"].as<JsonArrayConst>()) {
        if (point.size() != 2 || !is_finite_number(point[0]) || !is_finite_number(point[1])) {
            Log.error("Error: Invalid point for calibration replacement.\r\n");
            return false;
        }
        JsonArray newPoint = dataPoints.add<JsonArray>();
        newPoint.add(point[0].as<double>());
        newPoint.add(point[1].as<double>());
    }

    char filename[64];
    char tempFilename[64];
    snprintf(filename, sizeof(filename), "%s/%d-cal.json", CONFIG_DIR, color);
    snprintf(tempFilename, sizeof(tempFilename), "%s/%d-cal.tmp", CONFIG_DIR, color);

    // Stage the points in a temporary file, so the existing ones survive until everything else has succeeded.
    // This also rejects a list that is too large to be read back.
    if (!write_json_to_file(tempFilename, calDoc)) {
        Log.error("Error: Failed to write calibration file.\r\n");
        remove(tempFilename);
        return false;
    }

    const TiltCalData previous = config.tilt_calibration[color];
    config.tilt_calibration[color].x0 = coefficients["x0"].as<double>();
    config.tilt_calibration[color].x1 = coefficients["x1"].as<double>();
    config.tilt_calibration[color].x2 = coefficients["x2"].as<double>();

    // Renaming replaces the existing points in one step
    if (!config.save() || rename(tempFilename, filename) != 0) {
        Log.error("Error: Unable to save replacement calibration.\r\n");
        remove(tempFilename);
        config.tilt_calibration[color] = previous;
        if (!config.save()) {
            Log.error("Error: Unable to restore previous calibration coefficients.\r\n");
        }
        return false;
    }

    Log.notice("Calibration replaced for color %d (%d points)\r\n", color, (int)dataPoints.size());
    return true;
}

// Function to get calibration points for a specific color
bool getCalibrationPoints(uint8_t color, JsonDocument& doc) {
    if (color >= TILT_COLORS) {
        Log.error("Error: Invalid Tilt color: %d.\r\n", color);
        return false;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s/%d-cal.json", CONFIG_DIR, color);

    if (!filesystem_exists(filename)) {
        // Return empty array if file doesn't exist
        doc.to<JsonArray>();
        return true;
    }

    DeserializationError error = read_json_from_file(filename, doc);
    if (error) {
        Log.error("Error: Failed to parse calibration file: %s\r\n", error.c_str());
        return false;
    }

    return true;
}

// Function to clear calibration points for a specific color
bool clearCalibrationPoints(uint8_t color) {
    if (color >= TILT_COLORS) {
        Log.error("Error: Invalid Tilt color: %d.\r\n", color);
        return false;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s/%d-cal.json", CONFIG_DIR, color);

    if (filesystem_exists(filename)) {
        if (!(remove(filename) == 0)) {
            Log.error("Error: Failed to delete calibration file.\r\n");
            return false;
        }
        Log.notice("Calibration points cleared for color %d\r\n", color);
    }

    return true;
}

// Function to delete individual calibration data point by raw gravity
bool deleteCalibrationPoint(uint8_t color, double rawGravity) {
    if (color >= TILT_COLORS) {
        Log.error("Error: Invalid Tilt color: %d.\r\n", color);
        return false;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s/%d-cal.json", CONFIG_DIR, color);

    if (!filesystem_exists(filename)) {
        Log.error("Error: No calibration file exists for color %d.\r\n", color);
        return false;
    }

    // Load existing calibration data
    JsonDocument calDoc;
    DeserializationError error = read_json_from_file(filename, calDoc);
    if (error) {
        Log.error("Error: Failed to parse calibration file: %s\r\n", error.c_str());
        return false;
    }

    JsonArray dataPoints = calDoc.as<JsonArray>();

    // The form accepts 0.0001 SG steps. Allow for JSON round-off without
    // matching a neighboring point, including on high-resolution Tilts.
    bool found = false;
    for (int i = dataPoints.size() - 1; i >= 0; i--) {
        JsonArray point = dataPoints[i];
        if (point.size() >= 2 && point[0].is<double>() &&
            std::abs(point[0].as<double>() - rawGravity) < 0.00005) {
            dataPoints.remove(i);
            found = true;
            break;
        }
    }

    if (!found) {
        Log.error("Error: Calibration point with raw gravity %.3f not found.\r\n", rawGravity);
        return false;
    }

    // Save updated data back to file
    if (!write_json_to_file(filename, calDoc)) {
        Log.error("Error: Failed to write calibration file.\r\n");
        return false;
    }

    Log.notice("Calibration point deleted: color=%d, raw=%.3f\r\n", color, rawGravity);
    return true;
}

// Function to handle calibration data points via DELETE
bool processCalibrationDataDelete(const JsonDocument& json, bool triggerUpstreamUpdate) {
    // Extract required fields
    if (!json["color"].is<uint8_t>()) {
        Log.error("Error: Missing color field for calibration deletion.\r\n");
        return false;
    }

    uint8_t color = json["color"].as<uint8_t>();

    // Only an omitted rawGravity requests deletion of the whole file.
    JsonVariantConst rawGravity = json["rawGravity"];
    if (rawGravity.isUnbound()) {
        return clearCalibrationPoints(color);
    }
    return rawGravity.is<double>() && deleteCalibrationPoint(color, rawGravity.as<double>());
}
