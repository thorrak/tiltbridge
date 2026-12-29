#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <esp_timer.h>
#include <thorlog.h>

#include "jsonconfig.h"
#include "wifi_setup.h"
#include "sendData.h"
#include "tilt/tiltScanner.h"
#include "mqtt_client.h"
#include "version.h"
#include "url_utils.h"


void dataSendHandler::mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    dataSendHandler *self = static_cast<dataSendHandler*>(handler_args);
    esp_mqtt_event_handle_t event = static_cast<esp_mqtt_event_handle_t>(event_data);

    switch (static_cast<esp_mqtt_event_id_t>(event_id)) {
        case MQTT_EVENT_CONNECTED:
            Log.notice("MQTT connected to broker.\r\n");
            self->mqtt_connected = true;
            esp_mqtt_client_publish(event->client, self->mqtt_status_topic, "online", 0, 1, 1);
            break;
        case MQTT_EVENT_DISCONNECTED:
            Log.warning("MQTT disconnected from broker.\r\n");
            self->mqtt_connected = false;
            break;
        case MQTT_EVENT_ERROR:
            Log.error("MQTT error occurred.\r\n");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                Log.error("MQTT transport error: %d\r\n", event->error_handle->esp_transport_sock_errno);
            }
            break;
        default:
            break;
    }
}

void dataSendHandler::init_mqtt()
{
    // Checking for the WiFi Status is done in the data sending loop, but we also need to be sure we are connected to WiFi when we initialize the MQTT client
    if (!is_wifi_connected()) {
        return;
    }

    // If already initialized, stop and destroy the existing client
    if (mqtt_alreadyinit && mqtt_client != nullptr) {
        Log.verbose("MQTT already initialized. Stopping client.\r\n");
        // The broker discards our last will when we disconnect cleanly
        if (mqtt_connected)
            esp_mqtt_client_publish(mqtt_client, mqtt_status_topic, "offline", 0, 0, 1);
        esp_mqtt_client_stop(mqtt_client);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = nullptr;
        mqtt_connected = false;
        vTaskDelay(pdMS_TO_TICKS(250));
    }

    // Check if broker is configured
    if (strcmp(config.mqttBrokerHost, "") == 0 && strlen(config.mqttBrokerHost) == 0) {
        return;
    }

    // Resolve mDNS hostname if needed
    char broker_host[256];
    bool mdnsHost = isMDNS(config.mqttBrokerHost);

    if (mdnsHost) {
        if (!resolveHostToString(config.mqttBrokerHost, broker_host, sizeof(broker_host))) {
            Log.error("Failed to resolve mDNS host: %s\r\n", config.mqttBrokerHost);
            return;
        }
        Log.verbose("Initializing connection to MQTTBroker: %s (%s) on port: %d\r\n",
            config.mqttBrokerHost, broker_host, config.mqttBrokerPort);
    } else {
        strncpy(broker_host, config.mqttBrokerHost, sizeof(broker_host) - 1);
        broker_host[sizeof(broker_host) - 1] = '\0';
        Log.verbose("Initializing connection to MQTTBroker: %s on port: %d\r\n",
            config.mqttBrokerHost, config.mqttBrokerPort);
    }

    // Build the esp-mqtt configuration
    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.hostname = broker_host;
    mqtt_cfg.broker.address.port = config.mqttBrokerPort;
    mqtt_cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
    mqtt_cfg.credentials.client_id = config.mdnsID;
    mqtt_cfg.session.keepalive = config.mqttPushEvery < MQTT_MAX_KEEPALIVE ? config.mqttPushEvery : MQTT_MAX_KEEPALIVE;

    // Includes the mDNS ID so that TiltBridges sharing a base topic don't mark each other offline
    snprintf(mqtt_status_topic, sizeof(mqtt_status_topic), "%s/%s/status", config.mqttTopic, config.mdnsID);
    mqtt_cfg.session.last_will.topic = mqtt_status_topic;
    mqtt_cfg.session.last_will.msg = "offline";
    mqtt_cfg.session.last_will.qos = 1;
    mqtt_cfg.session.last_will.retain = 1;

    // esp-mqtt reconnects by itself after this long. It checks at half-interval
    // steps, so an attempt can occasionally be half an interval late. Don't also call
    // esp_mqtt_client_reconnect(), which cancels the wait and retries at once.
    mqtt_cfg.network.reconnect_timeout_ms = MQTT_RECONNECT_INTERVAL_MS;
    mqtt_cfg.buffer.size = 512;
    mqtt_cfg.buffer.out_size = 512;

    // Set username/password if configured
    if (strlen(config.mqttUsername) > 1) {
        mqtt_cfg.credentials.username = config.mqttUsername;
        mqtt_cfg.credentials.authentication.password = config.mqttPassword;
    }

    // Create the MQTT client
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == nullptr) {
        Log.error("Failed to initialize MQTT client.\r\n");
        return;
    }

    // Register event handler
    esp_mqtt_client_register_event(mqtt_client, MQTT_EVENT_ANY, mqtt_event_handler, this);

    // Start the client
    esp_err_t err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        Log.error("Failed to start MQTT client: %d\r\n", err);
        esp_mqtt_client_destroy(mqtt_client);
        mqtt_client = nullptr;
        return;
    }

    mqtt_alreadyinit = true;
    Log.verbose("MQTT client started.\r\n");
}

// Apply changed settings, and send the current readings as soon as the broker
// connects. This shares mqttTimer with the regular sends, so whichever send goes
// out first reschedules the next one and the reading isn't published twice.
void dataSendHandler::restart_mqtt()
{
    init_mqtt();
    send_mqtt = false;
    mqtt_send_pending = true;
    startTimer(mqttTimer, 5);  // Reports an error if we haven't connected by then
}

// Name used for a Tilt in topics and Home Assistant IDs. This is just the color
// unless several Tilts share it, in which case the MAC address is appended.
static void mqtt_tilt_id(const tiltHydrometer &th, char *out, size_t out_size)
{
    if (tilt_scanner.color_is_shared(th.m_color))
        th.id_str(out, out_size);
    else
        strlcpy(out, tilt_color_names[th.m_color], out_size);
}


bool dataSendHandler::send_to_mqtt() {
    bool result = false;

    if (strcmp(config.mqttBrokerHost, "") == 0 || strlen(config.mqttBrokerHost) == 0) {
        // No MQTT broker configured
        return false;
    }

    // A send that came due while disconnected goes out as soon as the broker
    // connects, rather than waiting for the next interval.
    if ((send_mqtt || (mqtt_send_pending && mqtt_connected)) && !send_lock) {
        send_mqtt = false;
        send_lock = true;

        // The MQTT task can change mqtt_connected at any point during this send
        const bool was_connected = mqtt_connected;
        if (was_connected) {
            Log.verbose("Publishing available results to MQTT Broker.\r\n");

            prepare_bridge_payload();

            for(tiltHydrometer & th : tilt_scanner.active_tilts()) {
                char tilt_id[TILT_ID_SIZE];
                char tilt_topic[64];
                mqtt_tilt_id(th, tilt_id, sizeof(tilt_id));
                snprintf(tilt_topic, sizeof(tilt_topic), "%s/tilt_%s", config.mqttTopic, tilt_id);

                // Prepare and send each of the four payloads
                prepare_temperature_payload(tilt_id, tilt_topic);
                prepare_gravity_payload(tilt_id, tilt_topic);
                prepare_battery_payload(tilt_id, tilt_topic);
                prepare_general_payload(&th, tilt_topic);
            }
        } else {
            Log.warning("MQTT disconnected. Will send once connected.\r\n");
        }

        // Track MQTT status
        mqtt_send_pending = !was_connected || !mqtt_connected;
        setTargetStatus(TARGET_MQTT, mqtt_send_pending ? SEND_ERR_MQTT_DISCONNECTED : SEND_OK);

        data_sender.startTimer(data_sender.mqttTimer, config.mqttPushEvery);
        send_mqtt = false;  // The old timer period may have expired during this send
        send_lock = false;
    }

    return result;
}



static void set_configuration_url(JsonDocument& payload) {
    char ip[16] = "";
    char url[25];
    get_local_ip(ip, sizeof(ip));
    snprintf(url, sizeof(url), "http://%s/", ip);
    payload["dev"]["cu"] = url;
}

// Home Assistant device ID for this TiltBridge, which is the parent of its Tilts.
// Like the entity IDs, this uses the mDNS ID so that a replacement TiltBridge can
// take over from the original.
static void bridge_device_id(char *out, size_t out_size) {
    snprintf(out, out_size, "%s_bridge", config.mdnsID);
}


void dataSendHandler::enrich_announcement(const char* topic, const char* tilt_id, JsonDocument& payload) {
    payload["stat_t"] = topic;
    payload["stat_cla"] = "measurement";  // Required for Home Assistant long-term statistics
    char deviceName[32];
    snprintf(deviceName, sizeof(deviceName), "Tilt %s", tilt_id);
    payload["dev"]["name"] = deviceName;
    char device_id[64];
    snprintf(device_id, sizeof(device_id), "%s_tilt_%s", config.mdnsID, tilt_id);
    payload["dev"]["ids"] = device_id;
    char bridge_id[48];
    bridge_device_id(bridge_id, sizeof(bridge_id));
    payload["dev"]["via_device"] = bridge_id;
    payload["dev"]["mdl"] = "Tilt Hydrometer";
    payload["dev"]["mf"] = "Baron Brew Equipment LLC";
    payload["dev"]["sw"] = version();
    payload["dev"]["sa"] = "Brewery";  // Suggested Area

    set_configuration_url(payload);
    // model and hw_version could be added, but it would require the Tilt object to determine Tilt vs. Tilt Pro


    payload["json_attr_t"] = topic;
    payload["json_attr_tpl"] = "{ \"Uptime\": \"{{ value_json.uptime_seconds }}\" }\n";

    // Mark the sensors unavailable when we go offline, or when we stop hearing from the Tilt
    payload["avty_t"] = mqtt_status_topic;
    const uint32_t expire_after = config.mqttPushEvery * 3;
    payload["exp_aft"] = expire_after > MQTT_MIN_EXPIRE_AFTER ? expire_after : MQTT_MIN_EXPIRE_AFTER;
}


// Announce the TiltBridge itself. Its only entity is the connection status.
void dataSendHandler::prepare_bridge_payload() {
    char m_topic[128];
    char uniq_id[48];
    char device_id[48];
    JsonDocument payload;

    snprintf(m_topic, sizeof(m_topic), "homeassistant/binary_sensor/%s_%s/status/config", config.mqttTopic, config.mdnsID);

    payload["name"] = "Status";
    payload["dev_cla"] = "connectivity";
    payload["ent_cat"] = "diagnostic";
    payload["stat_t"] = mqtt_status_topic;
    payload["pl_on"] = "online";
    payload["pl_off"] = "offline";
    snprintf(uniq_id, sizeof(uniq_id), "%s_status", config.mdnsID);
    payload["uniq_id"] = uniq_id;

    bridge_device_id(device_id, sizeof(device_id));
    payload["dev"]["ids"] = device_id;
    payload["dev"]["name"] = config.mdnsID;
    payload["dev"]["mdl"] = "TiltBridge";
    payload["dev"]["hw"] = hardware();
    payload["dev"]["sw"] = version();
    set_configuration_url(payload);

    publish_to_mqtt(m_topic, payload, true);
}


void dataSendHandler::prepare_temperature_payload(const char* tilt_id, const char* tilt_topic) {
    //Home Assistant Config Topic for Temperature
    char m_topic[128];
    char tilt_sensor_name[48];
    char uniq_id[80];
    char unit[10] = "\u00b0"; // Unicode for degree symbol
    JsonDocument payload;

    // Construct the MQTT topic string for temperature
    snprintf(m_topic, sizeof(m_topic), "homeassistant/sensor/%s_tilt_%s/temperature/config", config.mqttTopic, tilt_id);

    // Set up payload fields
    strcat(unit, config.tempUnit); // Append temperature unit after degree symbol
    payload["dev_cla"] = "temperature";
    payload["unit_of_meas"] = unit;
    payload["ic"] = "mdi:thermometer-lines";
    
    // Construct sensor name
    snprintf(tilt_sensor_name, sizeof(tilt_sensor_name), "Tilt Temperature - %s", tilt_id);
    payload["name"] = tilt_sensor_name;

    // Value template
    payload["val_tpl"] = "{{value_json.Temp}}";

    // Unique ID
    snprintf(uniq_id, sizeof(uniq_id), "%s_tilt_%s_temp", config.mdnsID, tilt_id);
    payload["uniq_id"] = uniq_id;

    enrich_announcement(tilt_topic, tilt_id, payload);
    // Serialize and publish
    publish_to_mqtt(m_topic, payload, true); // Retain flag set to true
}


void dataSendHandler::prepare_gravity_payload(const char* tilt_id, const char* tilt_topic) {
    //Home Assistant Config Topic for Sp Gravity
    char m_topic[128];
    char tilt_sensor_name[48];
    char uniq_id[80];
    JsonDocument payload;

    // Construct the MQTT topic string for specific gravity
    snprintf(m_topic, sizeof(m_topic), "homeassistant/sensor/%s_tilt_%sG/sp_gravity/config", config.mqttTopic, tilt_id);

    // Set up payload fields
    payload["unit_of_meas"] = "SG";
    payload["ic"] = "mdi:trending-down";
    
    // Construct sensor name
    snprintf(tilt_sensor_name, sizeof(tilt_sensor_name), "Tilt Specific Gravity - %s", tilt_id);
    payload["name"] = tilt_sensor_name;

    // Value template
    payload["val_tpl"] = "{{value_json.SG}}";

    // Unique ID
    snprintf(uniq_id, sizeof(uniq_id), "%s_tilt_%s_gravity", config.mdnsID, tilt_id);
    payload["uniq_id"] = uniq_id;

    enrich_announcement(tilt_topic, tilt_id, payload);
    // Serialize and publish
    publish_to_mqtt(m_topic, payload, true); // Retain flag set to true
}

void dataSendHandler::prepare_battery_payload(const char* tilt_id, const char* tilt_topic) {
    //Home Assistant Config Topic for Weeks On Battery
    char m_topic[128];
    char tilt_sensor_name[48];
    char uniq_id[80];
    JsonDocument payload;

    // Construct the MQTT topic string for weeks on battery
    snprintf(m_topic, sizeof(m_topic), "homeassistant/sensor/%s_tilt_%sWoB/weeks_on_battery/config", config.mqttTopic, tilt_id);

    // Set up payload fields
    payload["unit_of_meas"] = "weeks";
    payload["ic"] = "mdi:battery";
    
    // Construct sensor name
    snprintf(tilt_sensor_name, sizeof(tilt_sensor_name), "Tilt Weeks On Battery - %s", tilt_id);
    payload["name"] = tilt_sensor_name;

    // Value template
    payload["val_tpl"] = "{{value_json.WoB}}";

    // Unique ID
    snprintf(uniq_id, sizeof(uniq_id), "%s_tilt_%s_battery", config.mdnsID, tilt_id);
    payload["uniq_id"] = uniq_id;

    enrich_announcement(tilt_topic, tilt_id, payload);
    // Serialize and publish
    publish_to_mqtt(m_topic, payload, true); // Retain flag set to true
}

void dataSendHandler::prepare_general_payload(tiltHydrometer *th, const char* tilt_topic) {
    //General payload with sensor data
    char m_topic[128];
    char gravity[10];
    char temp[6];
    char battery_str[4]; // large enough for 0-255 and the null terminator
    JsonDocument payload;

    // Construct the MQTT topic string for general sensor data
    strlcpy(m_topic, tilt_topic, sizeof(m_topic));

    // Populate payload with sensor data
    payload["Color"] = tilt_color_names[th->m_color];
    payload["mac"] = th->m_address.toString();
    payload["uptime_seconds"] = esp_timer_get_time() / 1000000;
    payload["fermunits"] = "SG";
    th->cal_smooth_gravity_str(gravity, sizeof(gravity));
    payload["SG"] = gravity;
    th->converted_temp(temp, 6, false);
    payload["Temp"] = temp;
    payload["tempunits"] = config.tempUnit;
    th->get_weeks_battery(battery_str, 4);
    payload["WoB"] = battery_str;

    // Serialize and publish
    publish_to_mqtt(m_topic, payload, false); // Retain flag set to false for general data
}


bool dataSendHandler::publish_to_mqtt(const char* topic, JsonDocument& payload, bool retain) {
    if (!mqtt_connected || mqtt_client == nullptr) {
        Log.error("Failed to publish to MQTT - not connected\r\n");
        return false;
    }

    HeapBuffer payload_string = json_to_heap(payload);
    if (!payload_string) {
        Log.error("Failed to publish to MQTT - out of memory\r\n");
        return false;
    }

    // esp_mqtt_client_publish returns message_id on success (>=0), -1 on failure
    // Parameters: client, topic, data, len (0 = use strlen), qos (0), retain (0 or 1)
    int msg_id = esp_mqtt_client_publish(mqtt_client, topic, payload_string.get(), 0, 0, retain ? 1 : 0);
    bool result = (msg_id >= 0);
    if (result) {
        Log.verbose("Published to MQTT (msg_id=%d)\r\n", msg_id);
    } else {
        Log.error("Failed to publish to MQTT\r\n");
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    return result;
}
