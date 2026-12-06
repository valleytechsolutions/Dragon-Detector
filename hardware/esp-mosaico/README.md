# ESP-Mosaico port preparation

Status: development preparation. This is not an installable Dragon Detector
variant yet. The standalone SDK probe below is not the full firmware.

The intended port keeps the complete existing Dragon Detector feature set and
uses the shared rectangular renderer with the P4-style Command launcher. The
baseline and acceptance gates are recorded in `port.json`. Hardware-specific
work must not replace the main application with a reduced demonstration.

## Hardware

| Component | Integration requirement |
| --- | --- |
| ESP32-S31NRV16 | Native Wi-Fi and Bluetooth; use the existing radio backends, not the P4 coprocessor transport |
| 480 × 480 CO5300 QSPI panel | Full square layout; tear-free transfers; preserve theme artwork and custom hands |
| CST9220-series touch | Coordinate calibration, large touch targets, consistent upward Back gesture |
| 16 MB NOR / 16 MB PSRAM | Firmware and working buffers; retain the existing flash-budget checks |
| 128 MB SPI NAND | Separate file storage; not extra executable flash and not an SD card |
| ES8311 / NS4150B | Speaker, microphone and audio routing; validate mute, volume and amplifier sequencing |
| BQ27220 / haptic motor | Battery state, sleep, wake and feedback |
| BMI270 / two BMM150 sensors | Orientation and motion/magnetic sensor support |
| USB-C | USB OTG console, recovery and existing USB functions; verify reboot and reconnect behavior |
| Expansion connectors | Discover attached modules; initialize only identified modules through the vendor drivers |

No separate external RTC is documented in the reviewed board support package.
Verify internal clock retention across sleep and reset, plus USB and saved-Wi-Fi
time recovery. Do not report persisted timestamps as a continuously running
clock after a complete loss of power.

Use the eFuse hardware revision before driving board pins. V1.0 and V1.2 swap
LCD reset/clock and change the main I2C pins. The vendor BSP treats V1.1 as the
V1.2 mapping and rejects unknown revisions. Never guess a mapping when eFuse
is unreadable or unprogrammed. Keep the power-request pin high impedance
normally; it uses open-drain low for shutdown. The supply enable is active low.

The vendor modules cover camera, joystick, interaction (buttons, PIR, light,
IR and six RGB LEDs), ToF, thermal, relay and an 8 × 8 RGB matrix. Module
EEPROMs use 0x50 on the left and 0x51 on the right; camera is left-only.
Honor exclusive slot ownership and shared-bus constraints. Reuse the existing
detector alert categories/animations for an attached matrix, adapting to its
8 × 8 geometry. Do not program module EEPROMs during normal discovery.

Navigation uses large P4-style Command cards: swipe horizontally to browse,
tap to open, and swipe upward to return. Clock and radar use the full square
canvas. Keep each clock either analog or digital, retain the theme-specific
artwork/hands, and keep time-setting controls in System. A joystick module
can add physical navigation; the base device should not depend on a rotary
encoder that it does not have.

References:

- [ESP-Mosaico guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html)
- [V1.0 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide_v1.0.html)
- [Vendor BSP](https://github.com/esp-mosaico/esp-mosaico-bsp/tree/72705d960806c6c0890d465ce2e617ac9ea5beba)

## SDK boundary

The probes pin PioArduino 61.04.00 and Arduino-ESP32 4.0.0 / ESP-IDF 6.1.1.
The `esp32-s31-coreboard-1` definition supplies the
S31 compiler and memory configuration only; it is not a Mosaico display driver.

The pinned Mosaico BSP 0.2.0 requires ESP-IDF >=6.2. Arduino-ESP32 4.0.0 declares
ESP-IDF >=5.3,<6.2. These requirements do not overlap. Resolve this before
combining them: use a mutually supported SDK/BSP combination, or validate a
board-driver backport separately. Do not suppress the dependency check and
assume the combination works.

Arduino development commit `6793dff02773fcccce2faee1296a8ac8c451be9e` declares
ESP-IDF >=5.3,<6.3, which overlaps the BSP's requirement. This is the candidate
for a full IDF 6.2 integration; the combined board/application build is not yet
verified. Pin the IDF, Arduino and BSP revisions together rather than tracking
three moving development branches.

NimBLE-Arduino 2.6.0 and development commit
`34c0e99c6451e0abcf15369537910dd863d9cb05` both failed the S31 compatibility
probe in their bundled FreeRTOS/controller port (ISR signature and critical
nesting APIs). The separate `esp_mosaico_idf_nimble_probe` tests
`esp-nimble-cpp` commit `83b3a2338c86ca15cf7a198cff99dc81a9abeae3` against the
SDK's own NimBLE stack. Its CMake target allowlist does not yet include S31;
an IDF integration must address that explicitly. The PlatformIO compile/link
probe passed, but this does not validate an IDF build. Preserve upstream licenses and test runtime
initialization, scanning, connections and teardown before accepting a wrapper.

The BSP's LVGL adapter uses LVGL 9.5, while Dragon Detector uses LVGL 8.3.
Its optional raw panel/touch APIs allow retaining the existing renderer with
`CONFIG_BSP_DISPLAY_LVGL_ENABLE=n`; the application must provide its own LVGL
flush, touch and synchronization integration. This does not resolve the SDK
version conflict by itself.

NAND support also needs an explicit storage backend. Preserve the existing
logical paths for themes, badges, captures, recordings and music. A failed
mount must report an error, not format the user's storage. Avoid advertising
SD-card hardware on this variant. Preserve factory NAND content during bring-up.

## Existing implementation to carry over

| Area | Owning implementation | S31 work still required |
| --- | --- | --- |
| Detection, classifiers, radar and Hunt | `firmware/src/ui.cpp`, `radar_renderer.inc` and shared detector code | Native radio integration and physical receive tests |
| Existing Wi-Fi / Bluetooth research menus | `firmware/src/attack_frames.cpp`, `ble_lab.cpp` and `ui.cpp` | Audit platform guards, SDK compatibility and every menu entry |
| BLE Lab and GATT workflows | `firmware/src/ble_lab.cpp` | NimBLE API adaptation and controlled device tests |
| Room Motion and capture | `firmware/include/csi_motion.h` and shared radio code | CSI metadata/callback adaptation and storage integration |
| Biscuit / JCMK nodes and wardriving | `firmware/src/node_mode.cpp`, `node_radio.inc`, `wardrive.cpp` | ESP-NOW callbacks, pairing, start/stop and record delivery |
| Command navigation | `firmware/include/rectangular_launcher.h`, `firmware/src/rectangular_launcher.inc` | Bind the physical touch and function button |
| Themes, clocks, badges and timers | `rectangular_watch.inc`, `watch_faces.inc`, `personal_theme.cpp`, `badge.cpp`, `wearable.cpp` | Preserve all artwork and theme details at 480 × 480 |
| USB functions and time sync | `firmware/src/usb_drive.cpp`, `badusb.cpp`, `badusb_mode.cpp` and serial commands | Native OTG routing and reconnect/recovery tests |
| Audio and recording | `firmware/src/audio.cpp` and board audio drivers | ES8311/NS4150B, I2S, microphone and NAND files |
| Files, settings and history | `firmware/src/storage.cpp` and file consumers | NAND backend and persistent settings |
| Board sensors, power and modules | Vendor BSP onboard/module components | Revision-aware drivers and hardware acceptance |

A successful API probe does not establish any of these end-to-end capabilities.
The full application, radio behavior, file persistence and controls must each
be verified before the device is offered as a supported installation.

## Reproducible preparation checks

Checked on December 5, 2026:

- Native SDK and native-stack C++ BLE wrapper probes compile and link on S31,
  including initialization, client/server construction and shutdown APIs.
- Command launcher checks pass at 480 × 480 and the existing portrait and
  landscape sizes.
- Square full-frame/tile comparisons pass for 47 clock, 49 radar and 16
  personal-theme render cases.
- The full Mosaico application, board drivers and physical device remain
  unverified.

Use a separate PlatformIO core directory so the S31 toolchain does not replace
the dependencies used by existing board builds:

```powershell
$env:PLATFORMIO_CORE_DIR = "$env:USERPROFILE/.platformio-mosaico"
$env:PYTHONUTF8 = '1'
python -m platformio run -d hardware/esp-mosaico/sdk-probe
python -m platformio run -d hardware/esp-mosaico/sdk-probe -e esp_mosaico_idf_nimble_probe
python tools/test_rectangular_launcher.py --mosaico
python tools/render_waveshare206.py --size 480 480
```

The core probe type-checks and links Wi-Fi CSI/promiscuous callbacks, ESP-NOW,
native NimBLE and USB/HID interfaces. The additional wrapper probe checks the
existing C++ BLE API. The `esp_mosaico_nimble_probe` environment retains the
failing bundled-wrapper case for reproduction; it is not the default. A probe does
not start a radio, transmit, drive board GPIO, format storage or write eFuse.
Its USB output identifies it as a probe rather than production firmware.

The launcher test checks every app's reachability, bounds, swipe/tap separation,
Clock return and animation cleanup. The renderer compares full-frame and tiled
output at 480 × 480. These are host checks, not evidence of display timing or
touch behavior on a physical Mosaico.

## Bring-up order

1. Identify the physical revision and connected modules. Back up NOR and
   preserve NAND before any firmware replacement; record the working factory
   recovery procedure.
2. Resolve the SDK/BSP boundary and boot a revision-aware display/touch build.
   Confirm color, orientation, tearing, USB recovery and button behavior.
3. Connect the existing full application to native radio and storage drivers.
   Inventory every baseline menu and capability; keep unresolved items visible
   in development records rather than silently removing them.
4. Verify radio receive, node operation, time retention, audio, power/sleep,
   file integrity and each attached expansion module.
5. Package only the complete, tested application for the web flasher. Keep the
   preparation probe out of release manifests and hardware installation lists.
   Generate flash offsets from that build's flash arguments; the S31 probe
   bootloader starts at 0x2000, so do not reuse another ESP32 variant's offsets.
