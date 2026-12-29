//
// Created by John Beeler on 5/12/18.
//

#ifndef TILTBRIDGE_TILTSCANNER_H
#define TILTBRIDGE_TILTSCANNER_H

#include <NimBLEAdvertisedDevice.h>
#include <ArduinoJson.h>
#include <list>
#include <mutex>
#include <vector>

#include "tiltHydrometer.h"


#define BLE_SCAN_TIME 3 * 1000  // Milliseconds to scan

class ScanCallbacks: public NimBLEScanCallbacks
{
    void onResult(const NimBLEAdvertisedDevice *advertisedDevice) override;
};

class tiltScanner
{
public:
    tiltScanner();
    void init();
    void deinit();
    bool scan();

    bool wait_until_scan_complete();
    uint8_t load_tilt_from_advert_hex(const NimBLEAdvertisedDevice* advertisedDevice);
    JsonDocument tilt_to_json();
    void tilt_to_json_legacy(JsonDocument &doc);

    std::size_t tilt_count();
    void clear_tilts();

    // Copies of the Tilts heard from recently. The BLE, web server and main loop
    // tasks all use the Tilt list, so it is only accessed with m_tilts_mutex held.
    // Working from copies means a slow send doesn't hold the lock.
    std::vector<tiltHydrometer> active_tilts();

    // True once two Tilts of this color have been active at the same time. Stays
    // true until restart (or clear_tilts) so that a Tilt's published identity
    // doesn't change whenever the other one drops out.
    bool color_is_shared(uint8_t color);

private:
    ScanCallbacks *callbacks;
    bool shouldRun;

    std::mutex m_tilts_mutex;  // Protects m_tilt_devices and m_shared_colors
    std::list<tiltHydrometer> m_tilt_devices;
    uint8_t m_shared_colors = 0;  // Bitmask by color number

    // These require m_tilts_mutex to be held by the caller
    tiltHydrometer* get_tilt(const NimBLEAddress devAddress, uint8_t color);
    tiltHydrometer* get_or_create_tilt(const NimBLEAddress devAddress, uint8_t color);
    void drop_expired_tilts();
};

extern tiltScanner tilt_scanner;

#endif //TILTBRIDGE_TILTSCANNER_H
