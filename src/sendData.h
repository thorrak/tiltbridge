#ifndef TILTBRIDGE_SENDDATA_H
#define TILTBRIDGE_SENDDATA_H

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <ArduinoJson.h>

#include "mqtt_client.h"
#include "tilt/tiltHydrometer.h"
#include "targets/send_json_str.h"

// pdMS_TO_TICKS(seconds * 1000) overflows its intermediate product at
// 4295 seconds on a 1 kHz build. Convert whole seconds directly to ticks.
constexpr TickType_t sendTimerTicks(uint32_t seconds) {
    return seconds <= portMAX_DELAY / configTICK_RATE_HZ ? seconds * configTICK_RATE_HZ : 0;
}

// Send target identifiers for error tracking
enum SendTargetID : uint8_t {
    TARGET_LEGACY_FERMENTRACK = 0,
    TARGET_FERMENTRACK,
    TARGET_BREWERS_FRIEND,
    TARGET_BREWFATHER,
    TARGET_USER_TARGET,
    TARGET_GRAINFATHER,
    TARGET_BREW_STATUS,
    TARGET_TAPLISTIO,
    TARGET_GOOGLE_SHEETS,
    TARGET_MQTT,
    TARGET_INFLUXDB,
    TARGET_COUNT
};

// Error codes for send target status (interpreted by UI)
enum SendError : uint8_t {
    SEND_OK = 0,                        // Last send succeeded
    SEND_ERR_CONNECTION_FAILED = 1,     // TCP/DNS/TLS connection failure
    SEND_ERR_AUTH_FAILED = 2,           // HTTP 401/403, invalid credentials
    SEND_ERR_NOT_FOUND = 3,            // HTTP 404
    SEND_ERR_SERVER_ERROR = 4,         // HTTP 5xx
    SEND_ERR_BAD_REQUEST = 5,          // HTTP 400, malformed request or missing config
    SEND_ERR_RATE_LIMITED = 6,         // HTTP 429
    SEND_ERR_OTHER = 7,                // Other/unknown error
    SEND_ERR_MQTT_DISCONNECTED = 8,    // Not connected to MQTT broker
    // Fermentrack 2 specific errors
    SEND_ERR_FT2_INVALID_USER_OR_KEY = 9,   // User not found / invalid or missing API key / missing username
    SEND_ERR_FT2_MALFORMED_REG = 10,        // Missing GUID / hardware type / firmware version / device ID
    SEND_ERR_FT2_REG_INVALID = 11,          // Registration invalid (device ID/API key rejected)
    SEND_ERR_FT2_NO_BREWHOUSE = 12,         // User has no brewhouse
};

// Tracks the most recent send result for each target
struct SendTargetStatus {
    SendError lastError = SEND_OK;      // Most recent error code
    uint32_t lastAttemptTime = 0;       // uptime seconds when last attempted
};

#define GSCRIPTS_DELAY (10 * 60)       // 10 minute delay between pushes to Google Sheets directly
#define BREWERS_FRIEND_DELAY (15 * 60) // 15 minute delay between pushes to Brewer's Friend
#define BREWFATHER_DELAY (15 * 60)     // 15 minute delay between pushes to Brewfather
#define GRAINFATHER_DELAY (15 * 60)    // 15 minute delay between pushes to Grainfather
#define USER_TARGET_DELAY (10 * 60)    // 10 minute delay between pushes to user specified send target

#define FERMENTRACK_DELAY (5 * 60)    // 5 minute delay between pushes to Fermentrack

#define BREWFATHER_MIN_KEY_LENGTH 5
#define BREWERS_FRIEND_MIN_KEY_LENGTH 12
#define BF_SIZE 192
#define GF_SIZE 256
#define FERMENTRACK_MIN_URL_LENGTH 9
#define BREWSTATUS_MIN_URL_LENGTH 12
#define GSCRIPTS_MIN_URL_LENGTH 24
#define GSCRIPTS_MIN_EMAIL_LENGTH 7
#define GSHEETS_RESPONSE_SIZE 1024
#define INFLUXDB_MIN_URL_LENGTH 12
#define INFLUXDB_DATA_SIZE 2048

#define MQTT_RECONNECT_INTERVAL_MS (10 * 1000)  // Wait between attempts to reach the MQTT broker
#define MQTT_MAX_KEEPALIVE 60          // Seconds. The broker reports us offline after 1.5x the keepalive
#define MQTT_MIN_EXPIRE_AFTER (5 * 60) // Seconds. Sends to other targets can hold up MQTT sends for a while

// This is me being lazy and simplifying the reuse of code. The formats for Brewer's
// Friend and Brewfather are basically the same so I'm combining them together
// in one function. I'm being even lazier by adding a user defined "send target"
// (user specified URL) to the same code block.
#define BF_MEANS_BREWFATHER 1
#define BF_MEANS_BREWERS_FRIEND 2
#define BF_MEANS_USER_TARGET 3

class dataSendHandler
{
public:
    dataSendHandler();
    void init();
    void init_mqtt();
    void restart_mqtt();
    void process();

    bool send_to_google();
    bool send_to_legacy_fermentrack();
    bool send_to_fermentrack();
    bool send_to_brewstatus();
    bool send_to_taplistio();
    bool send_to_mqtt();
    bool send_to_bf_and_bf(uint8_t which_bf); // Handler for both Brewer's Friend and Brewfather
    bool send_to_grainfather();
    bool send_to_bf_and_bf();
    bool send_to_influxdb();

    // Error tracking
    SendTargetStatus targetStatus[TARGET_COUNT];
    void setTargetStatus(SendTargetID target, SendError error);
    static SendError httpCodeToSendError(int16_t httpCode);

    // Send Timers (FreeRTOS software timers)
    TimerHandle_t legacyFermentrackTimer;
    TimerHandle_t fermentrackTimer;
    TimerHandle_t brewersFriendTimer;
    TimerHandle_t brewfatherTimer;
    TimerHandle_t userTargetTimer;
    TimerHandle_t grainfatherTimer;
    TimerHandle_t brewStatusTimer;
    TimerHandle_t taplistioTimer;
    TimerHandle_t gSheetsTimer;
    TimerHandle_t mqttTimer;
    TimerHandle_t influxdbTimer;

    // Timer management methods
    void createTimers();
    void startTimer(TimerHandle_t timer, uint32_t periodSeconds);

    // Send Semaphores
    bool send_legacy_fermentrack = false;
    bool send_fermentrack = false;
    bool send_brewersFriend = false;
    bool send_brewfather = false;
    bool send_userTarget = false;
    bool send_grainfather = false;
    bool send_brewStatus = false;
    bool send_taplistio = false;
    bool send_gSheets = false;
    bool send_mqtt = false;
    bool send_influxdb = false;

private:
    bool send_lock = false;

    // MQTT Stuff
    esp_mqtt_client_handle_t mqtt_client = nullptr;
    bool mqtt_alreadyinit = false;
    bool mqtt_connected = false;
    bool mqtt_send_pending = false;  // Send as soon as the broker connects
    char mqtt_status_topic[80] = ""; // Reads "online" or "offline" (the latter also being our last will)

    static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);

    bool publish_to_mqtt(const char* topic, JsonDocument& payload, bool retain);


    void prepare_bridge_payload();
    void prepare_temperature_payload(const char* tilt_id, const char* tilt_topic);
    void prepare_gravity_payload(const char* tilt_id, const char* tilt_topic);
    void prepare_battery_payload(const char* tilt_id, const char* tilt_topic);
    void prepare_general_payload(tiltHydrometer *th, const char* tilt_topic);
    void enrich_announcement(const char* topic, const char* tilt_id, JsonDocument& payload);

};


extern dataSendHandler data_sender;

#endif //TILTBRIDGE_SENDDATA_H
