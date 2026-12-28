#ifndef TILTBRIDGE_TILTHYDROMETER_H
#define TILTBRIDGE_TILTHYDROMETER_H

#include <cstdint>
#include <cstddef>
#include <NimBLEAddress.h>
#include <ArduinoJson.h>


// Internally, we keep track of the Tilt colors by index
#define TILT_COLOR_RED    0
#define TILT_COLOR_GREEN  1
#define TILT_COLOR_BLACK  2
#define TILT_COLOR_PURPLE 3
#define TILT_COLOR_ORANGE 4
#define TILT_COLOR_BLUE   5
#define TILT_COLOR_YELLOW 6
#define TILT_COLOR_PINK   7

#define TILT_COLORS 8
#define TILT_ID_SIZE 24  // Fits the output of tiltHydrometer::id_str()
#define TILT_NONE 255 // Alternative to a tilt color


#define TILT_COLOR_RED_UUID    "a495bb10c5b14b44b5121370f02d74de"
#define TILT_COLOR_GREEN_UUID  "a495bb20c5b14b44b5121370f02d74de"
#define TILT_COLOR_BLACK_UUID  "a495bb30c5b14b44b5121370f02d74de"
#define TILT_COLOR_PURPLE_UUID "a495bb40c5b14b44b5121370f02d74de"
#define TILT_COLOR_ORANGE_UUID "a495bb50c5b14b44b5121370f02d74de"
#define TILT_COLOR_BLUE_UUID   "a495bb60c5b14b44b5121370f02d74de"
#define TILT_COLOR_YELLOW_UUID "a495bb70c5b14b44b5121370f02d74de"
#define TILT_COLOR_PINK_UUID   "a495bb80c5b14b44b5121370f02d74de"

#define TILT_NO_DATA_RECEIVED_EXPIRATION (5 * 60 * 1000) // expire in 5 minutes if we didn't read any values in that time. in ms

//#define BLE_PRINT_ALL_DEVICES 1

class tiltHydrometer
{
public:
    explicit tiltHydrometer(NimBLEAddress address, uint8_t color);

    bool set_values(uint16_t i_temp, uint16_t i_grav, uint8_t i_tx_pwr, int8_t current_rssi);

    void uncal_smooth_gravity_str(char* output, size_t output_size);
    void cal_smooth_gravity_str(char* output, size_t output_size);
    void latest_gravity_str(char* output, size_t output_size);
    void cal_smooth_gravity_display_str(char* output, size_t output_size);

    // Identifies this Tilt for as long as it keeps its MAC address: "Green_a1b2c3d4e5f6".
    // The color is needed because combined Tilts all report the TiltBridge's own MAC.
    void id_str(char* output, size_t output_size) const;
    JsonDocument to_json(bool legacy_keys);
    void converted_temp(char* output, size_t output_size, bool fahrenheit_only);
    void get_weeks_battery(char* output, size_t output_size);
    bool is_celsius() const;

    static uint8_t uuid_to_color_no(const char* uuid);
    static double sg_to_plato(double sg);
    static double sg_to_brix(double sg);

    uint16_t raw_temp;              // The raw temperature value last read from the Tilt
    uint16_t temp;                  // The calibrated temperature value last read from the Tilt

    uint16_t version_code;
    int8_t rssi;

    uint8_t weeks_since_last_battery_change;

    bool receives_battery;  // Tracks if this tilt sends battery life
    bool tilt_pro;  // Tracks if this tilt is "high resolution" or not (ie. is a Tilt Pro)
    uint8_t m_color;  // Color number (0-7) for lookups

    NimBLEAddress m_address;

    bool expired();

private:
    void grav_to_str(uint16_t grav, char* output, size_t output_size);

    uint16_t latest_gravity;        // The latest (unsmoothed) uncalibrated, uncorrected gravity value read from the Tilt (used for the calibration workflow)
    uint16_t uncal_smooth_gravity;  // The uncalibrated, smoothed, temperature corrected gravity value last updated from the Tilt (sent to Fermentrack which applies its own calibration)
    uint16_t cal_smooth_gravity;    // The calibrated, smoothed, temperature corrected gravity value last updated from the Tilt (sent to most places)
    uint32_t last_grav_value_1000;  // The uncalibrated, uncorrected, smoothed gravity value last updated from the Tilt, multiplied by 1000 (used for the smoothing algorithm)


    unsigned long m_lastUpdate; // Keep track of when we last updated and stop propagating out stale information
    bool m_has_sent_197;        // Used to determine if the tilt sends battery life (a 197 tx_pwr followed by a non-197 tx_pwr)
    double apply_calibration(double d_grav);
};

extern const char* tilt_color_names[];
extern const char* api_color_names[];
extern const uint32_t tilt_text_colors[];

#endif //TILTBRIDGE_TILTHYDROMETER_H
