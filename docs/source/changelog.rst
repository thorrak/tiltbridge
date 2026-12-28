Changelog
#########


v2.0.0 - Unreleased - New UI & Fermentrack 2 Support
-------------------------------------------

- New Vue-based UI with improved performance and responsiveness
- Support for Fermentrack 2 and Fermentrack.net
- ESP32-S3 Support
- New Internationalization Support - Initially supporting English, Spanish, Portuguese, German, and Dutch
- Completely rebuilt calibration workflow
- Add export and import of Tilt calibrations, for backup or for copying between devices
- Remove support for cubic (3rd degree) calibration equations
- Converted from Arduino framework to ESP-IDF Framework
- Add support for InfluxDB 2.x as a data target
- Rebuilt WiFi provisioning workflow & reconnection logic
- Added support for a wider variety of TFT displays
- Combined ESP32 versions into single "small TFT" and "large TFT" builds with runtime hardware detection
- Add support for changing the displayed gravity units to Plato
- Add last received timestamp to Web UI
- Change MQTT Payload (renames `timeStamp` to `uptime_seconds`, and updates HAST autodiscovery messages)
- Add (and display) error tracking for send target HTTP requests
- Add optional support for combining Tilt devices by color
- Publish Tilts that share a color to separate MQTT topics (``tilt_$colour_$mac``) when they are not being combined, and
  add ``mac`` to the MQTT payload and as an InfluxDB tag
- Wait at least 10 seconds between MQTT connection attempts, and send any overdue reading as soon as the broker connects
- Fix saving an edited MQTT broker port from the web UI
- Show an error in the web UI when saving settings fails, instead of always reporting success
- Fix truncated Home Assistant unique IDs when using a long mDNS ID
- Mark Home Assistant sensors unavailable when TiltBridge goes offline or stops hearing from a Tilt, rather than showing
  the last reading indefinitely
- Add TiltBridge to Home Assistant as a device with a connection status, and show its Tilts as connected through it
- Include the mDNS ID in Home Assistant device IDs, so that Tilts of the same color on different TiltBridges are no longer
  merged into one device
- Add ``guid`` to ``/api/version/`` and the mDNS record, and a stable ``id`` for each Tilt to ``/api/json/``
- Support the new `Home Assistant integration <https://github.com/thorrak/tiltbridge_home_assistant>`_, which reads from
  TiltBridge directly, without MQTT
- Fix a potential crash when a Tilt was added or removed while its readings were being sent or displayed
- Fix ``last_attempt_at`` in ``/api/errors/`` wrapping every minute
- Report a send target error if any Tilt fails to send, rather than only the last one
- Send temperatures to Brewfather, Brewer's Friend, and User Target in the configured temperature unit (previously always
  Fahrenheit). User Target receivers must check ``temp_unit`` rather than assuming Fahrenheit.


v1.2.4 - Aug 28, 2024 - Disable Parse Cloud
-------------------------------------------

- Removed support for Parse ("TiltBridge Cloud")


v1.2.2 - Mar 3, 2024 - New Data Senders
---------------------------------------

- New unified data sender for non-MQTT endpoints
- Rewrote MQTT data sender to be more efficient
- Add additional information to MQTT autodiscovery messages for Home Assistant
- Add 'Weeks on Battery' to MQTT messages


v1.2.1 - Jun 4, 2023 - Minor Bugfixes
-------------------------------------

- Fix toggling between Celsius and Fahrenheit
- Fix logo color on TFT


v1.2.0 - Jan 9, 2023 - Fix OLED & Refactor LCD Code
---------------------------------------------------

- Fix OLED firmware
- Refactor LCD code to combine "D32 TFT" and "ESPI TFT" code
- Replace existing M5 libraries with (existing) ESPI TFT library
- Add new "User Target" data destination
- Add support for OLED display at pins 17 & 18


v1.1.3 - Aug 18, 2022 - Fix WiFi Manager
----------------------------------------

- Fix WiFiManager (Resolves "white screen" loop on D32 builds)
- Update/lock library versions


v1.1.2 - Jul 26, 2022 - Fix TFT Firmware
----------------------------------------

- Change to using 4MB partition scheme for TFT firmware


v1.1.1 - Feb 18, 2022 - TiltBridge Cloud Support
------------------------------------------------

- Increased MQTT client size to support 1.1.0 additions
- Fix Home Assistant MQTT autodiscovery (Thanks @pletch)
- Add TiltBridge Cloud support (Thanks @djmarlow)
- Change to using 4MB partition scheme for non-TFT firmware


v1.1.0 - Jan 12, 2022 - Grainfather & Taplistio Support
-------------------------------------------------------

- Added Grainfather as a push target (Thanks @teanooki!)
- Added Taplistio as a push target (Thanks @TaplistIO!)
- Fixed typo in Brewfather log messages
- Added placeholder page when waiting for the first GSheets push
- Added 24 hour reboot timer to improve overall stability
- Shorten logo display time by 60%
- Added reboot if reconnecting to WiFi fails after some time
- Send 'uniq_id' as part of MQTT config messages
- Change MQTT keep alive timing to seconds to match MQTT spec
- Replaced WiFi management libraries & WiFi reconnection process
- Refactored configuration storage backend for performance
- Changed "Invert TFT" option to also work for OLED screens


v1.0.2 - Feb 19, 2021 - Calibration Bugfixes
--------------------------------------------

- Fixed bugs in calibration workflow
- Display calibration functions on calibration page


v1.0.1 - Feb 16, 2021 - Bugfixes & Configuration Tweaks
-------------------------------------------------------

- Rewrite code for storing/loading Google Sheets configuration
- Fix issue that can cause Google Sheets posts to periodically fail
- Corrected delay timers for Google Sheets, Brewer's Friend, and BrewFather
- Other behind-the-scenes cleanup


v1.0.0 - Feb 12, 2021 - UI Overhaul, Scanner Overhaul, and loads more
---------------------------------------------------------------------

This is a significant release, and is the result of a large number of changes over the past few weeks. Of note - this
update touched virtually every line of code in some fashion (300+ commits!). I cannot express enough gratitude towards
the primary authors of this update - @lbussy and @pletch.

- Considerable user interface improvements
- Added "Weeks on Battery", Tilt Pro detection, and signal strength to dashboard
- Refactored large chunks of code for performance
- Converted from synchronous to asynchronous HTTP server
- Converted to use ticker-based timers for data sending
- Removed nlohmann JSON library in favor of ArduinoJson
- Updated to latest BLE library (thanks @h2zero!)
- Switched TFT libraries, and combined eSPI and full-size TFT code
- Updated TiltBridge logo on OLED screens
- Partially automated update of version information
- Added uptime/last crash statistics to "About" page
- Added "Factory Reset" option which removes WiFi configuration and push target settings
- Changed: Multiple endpoints for settings updates
- Fixed bug where configuration AP could drown out other devices on nearby channels
- Added note to TFT at first boot about screen rotation being configurable



v0.2.3 - Dec 28, 2020 - Performance Tweaks & Home Assistant Support
-------------------------------------------------------------------

- Added specific MQTT subtopics to support Home Assistant (Thanks Pletch/Kidmock!)
- Added Google Sheets timezone support (Thanks Pletch!)
- Fix edge case involving two Tilts of the same color, but of different hardware versions (Thanks Pletch!)
- Fix race condition involving mDNS updates (Thanks Pletch!)
- Clean up favicon links (Thanks Pletch!)


v0.2.2 - Dec 22, 2020 - MQTT and Tilt Pro
-----------------------------------------

- Added support for Tilt Pro devices
- Added MQTT support (Thanks Pletch!)
- Add gravity smoothing support - except when sending to Fermentrack/BrewPiRemix (Thanks Pletch!)
- Add toggleable Celsius support (Thanks ricnewton!)
- Add support for rotated (e.g. Lolin v1.1.0) TFT Screens (Thanks Pletch!)
- Numerous bugfixes/cleanups (Thanks Pletch!)
- Properly capture/filter the "version" info sent on wake by v3 Tilts
- Added version information to about.htm
- Results are now expired after 5 minutes if no signal is received from a Tilt
- Renamed Fermentrack support to indicate it also works for BrewPi Remix (Thanks lbussy!)
- Changing the mDNS ID now resets the controller
- Update to latest version of Bluetooth library



v0.2 - June 19, 2020 - Brewfather, Brewstatus, and Secure GScripts Support
--------------------------------------------------------------------------

- Adds support for communicating with Google Scripts directly over HTTPS (no more proxy!)
- Adds Brewfather support
- Adds Brewstatus support
- Refactored Bluetooth stack
- Removed OTA update support



v0.1 - Mar 31, 2019 - Initial Release
-------------------------------------

- Initial release of TiltBridge!