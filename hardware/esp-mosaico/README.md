# ESP-Mosaico CoreBoard v1.2 beta

The Dragon Detector **0.14.18** beta candidate for **ESP-Mosaico CoreBoard v1.2**
is identified as **0.14.18-mosaico-beta.1**. Its native ESP32-S31 application
integrates the shared detector and the board drivers described below.
Physical validation is pending. This profile does not establish support for
CoreBoard v1.0, v1.1, another ESP32-S31 board, or expansion modules.

A separate **fresh-install beta** package is available in the
[Mosaico web installer](https://valleytech-dragon-detector.pages.dev/mosaico.html).
It uses the Dragon Detector NOR partition layout, so it is not an
in-place factory application update. Back up the factory NOR image and inspect
the installed partition table before installing. Preserve factory NAND data;
the application does not format NAND when a mount fails. The diagnostic and
SDK probe images are not installation packages.

## Hardware and implemented software

The main application uses a 480 × 480 square renderer and the Command
launcher. Swipe horizontally to browse its cards, tap to open an app, and
swipe upward to return. The function button opens Command on a short press
outside the timer, controls the timer when it is open, and opens Clock on a
long press. Clock and radar use the full square canvas.

| Area | Implemented integration | Physical acceptance still required |
| --- | --- | --- |
| Display and touch | CO5300 QSPI panel, LVGL 8.3 flush synchronization, CST9220-series touch, square launcher and gestures | Color, orientation, transfer timing, sustained touch and edge accuracy |
| Touch recovery | Bounded initialization retries; quiet polls preserve contact; reads during display transfers queue taps made between UI passes; sustained faults cancel the gesture and require a decoded finger lift before another selection | Controller recovery, quick taps during radar redraws and repeated navigation on the actual panel |
| Detection and radar | Native Wi-Fi and native-stack Bluetooth backends, shared classifications, radar, Hunt and nearby contacts | Real reception, coexistence, range and controller recovery |
| Survey tools | CSI motion, passive capture, node survey and logging integrations | CSI behavior, node pairing, delivery and recorded data |
| Themes and personal screens | Square clock faces, radar themes, file-based badges, custom themes, stopwatch, laps and locksport timers | Artwork readability, smoothness and touch behavior |
| Files and settings | NOR settings/history and a separate SPI-NAND file backend preserving the logical asset, capture, recording and music paths | NAND mount compatibility, file integrity and retention after restart |
| Audio | ES8311 codec, NS4150B amplifier sequencing, speaker alerts, microphone recording and media playback | Speaker levels, microphone quality and sustained recording/playback |
| Battery and feedback | BQ27220 state-of-charge readings and haptic feedback | Battery accuracy, charging indication and vibration strength |
| Onboard sensors | BMI270 and both BMM150 sensors, retryable initialization and on-demand health/read diagnostics | Sensor readiness, axes and useful readings |
| Power-off | BSP shutdown request after busy checks, file closure and NAND synchronization; restored logging/radio if USB keeps the board powered | Battery power-off, startup and USB-powered fallback |
| USB and clock | Application CDC console, file transfer and USB/saved-Wi-Fi clock synchronization | Disconnect/reconnect, transfers, ROM recovery and time synchronization |

These are software integrations, not a claim of verified hardware parity.
Native build and emulator checks cannot establish radio reception, NAND
retention, audio quality, battery behavior or physical touch reliability.

## Limits

- **Passive radio workflows:** Bluetooth browsing, payload inspection and the
  report-rate analyzer use received advertisements. Active Bluetooth scanning
  and Wi-Fi/Bluetooth transmission tests remain unavailable on this native port.
- **No external RTC:** the board support package does not document a separate
  battery-backed RTC. A saved timestamp is not a clock that continued running
  through total power loss. Time can be restored through USB or saved Wi-Fi.
- **No sleep support:** a verified wake configuration is not implemented.
  Power-off is a separate BSP-controlled operation. USB may keep the system
  powered after a shutdown request.
- **No USB disk mode:** CDC file transfer is available; the NAND is not exposed
  as a USB mass-storage disk.
- **No microSD slot:** the 128 MB SPI NAND is file storage, not extra executable
  flash. Firmware uses 16 MB NOR; working memory includes 16 MB PSRAM.
- **No expansion module apps or discovery:** camera, joystick, interaction,
  ToF, thermal, relay and RGB-matrix modules are outside this beta's supported
  capabilities. Normal operation does not write their EEPROMs.

The BSP reads the hardware revision from eFuse before selecting its pin map.
Unknown or unreadable revisions must not be guessed. Although the BSP also
contains older revision maps, this installer is intended only for CoreBoard
v1.2. The shutdown request uses open-drain low on GPIO57 and returns to high
impedance if execution continues; it never actively drives that pin high.

The `mosaico status` and `touch status` console commands report touch error,
recovery and cancellation counters; whether a finger lift is required;
capability flags; battery/IMU/magnetometer readiness; and on-demand sensor
readings with validity flags. `CLOCK_DIAGNOSTICS` reports the absence of an
external RTC.

## Native SDK and build

The native application uses ESP-IDF 6.2 with a compatible Arduino development
revision and the pinned Mosaico BSP. Arduino-ESP32 4.0.0 / ESP-IDF 6.1.1 does
not satisfy this BSP's ESP-IDF requirement. The application uses the SDK's
native NimBLE stack through the C++ wrapper below; the older bundled
NimBLE-Arduino probe is not the application radio backend.

The BSP's optional LVGL adapter targets LVGL 9.5. Dragon Detector retains
LVGL 8.3 through the BSP's raw panel/touch APIs with
`CONFIG_BSP_DISPLAY_LVGL_ENABLE=n`.

| Component | Revision |
| --- | --- |
| ESP-IDF | `528030656a8b10decb096b811a1bdd5ddc1eb4dd` |
| `arduino-esp32` | `6793dff02773fcccce2faee1296a8ac8c451be9e` |
| `arduino-lib-builder` | `f8c47bb1edbc917b35b71234799243ac5b31848b` |
| `esp-nimble-cpp` | `83b3a2338c86ca15cf7a198cff99dc81a9abeae3` |
| `esp-mosaico-bsp` | `72705d960806c6c0890d465ce2e617ac9ea5beba` |

Place the four component checkouts under `.work` and activate the pinned
ESP-IDF environment. Apply `patches/arduino-idf62-gcc16.patch` to
Arduino-ESP32 and `patches/tinyusb-component-name.patch` to Arduino Lib Builder.
From the repository root:

```powershell
$build = Join-Path (Get-Location) '.work/mosaico-build'
idf.py --preview -C hardware/esp-mosaico/app -B $build -DIDF_TARGET=esp32s31 "-DSDKCONFIG=$build/sdkconfig.dd" build
```

Package the main application using its generated flash arguments. The S31
bootloader starts at `0x2000`; offsets from another ESP32 variant must not be
reused. Preserve the package's ESP32-S31 target and 16 MB NOR configuration.

## Validation status

Earlier native application builds linked successfully and reached
`DRAGON READY` in a CoreBoard v1.2 emulator. Simulated touch exercised Command,
Radar, Clock, Settings and Stopwatch, including start, lap and pause. Shared
host checks covered square launcher bounds, clock navigation, artwork and
full-frame/tiled rendering. A separate emulator-only NOR fixture exercised
LittleFS; it did not verify physical SPI-NAND compatibility.

The current candidate adds a passing host regression that compiles the actual
touch, sensor initialization, shutdown and event-log routines. It exercises
initialization failure/retry, taps between UI passes, fault cancellation order, real-lift rearming,
page changes, timer wraparound, independent sensor retries, busy shutdown
guards, failed NAND synchronization and USB-powered shutdown fallback.
It also verifies that event logging opens the next CSV segment after fallback,
and that a failed NAND wake keeps logging disabled.

The earlier 0.14.13-mosaico-beta.1 native application built successfully and occupied
4,345,760 bytes of its 6,815,744-byte application slot, leaving 2,469,984 bytes
free. The exact five-image release package boots from its fresh NOR layout in
the CoreBoard v1.2 emulator, passes all 23 startup self-tests, and initializes
Badge Studio storage at 480-pixel resolution. Clock navigation and stopwatch
start, lap and pause sequences complete with no emulator fault or restart.
The firmware, bootloader, partitions, OTA data and stock LittleFS image pass
the dedicated browser installer checks. Physical validation remains false.

Those emulator and size measurements describe the earlier release. The
0.14.18 package records its own exact source revision, application size and
checksums in `build-info.json`. Its release checks require a native build,
two independent exact relinks, and a relink after rebuilding an Arduino
archive member from the shipped corresponding source. They do not establish
physical acceptance.

The [0.14.18 dependency materials](https://valleytech-dragon-detector.pages.dev/resources/mosaico-build-materials-0.14.18-beta1/README.html)
accompany this beta's package with corresponding Arduino source,
compatibility patches, dependency notices and relinkable objects.

Relevant host checks, run from the repository root:

```powershell
python tools/test_rectangular_launcher.py --mosaico
python tools/test_clock_navigation.py --native .work/node-render/native --board esp_mosaico
python tools/test_mosaico_backends.py
python tools/test_mosaico_input.py
python tools/test_ble_scan_policy.py
python tools/test_recon_lifecycle.py
python tools/test_ble_browsing_ui.py --native .work/node-render/native --profile BOARD_ESP_MOSAICO
python tools/render_waveshare206.py --size 480 480
```

For isolated SDK probes, use a separate PlatformIO core directory so their
toolchain does not replace dependencies used by other boards:

```powershell
$env:PLATFORMIO_CORE_DIR = "$env:USERPROFILE/.platformio-mosaico"
$env:PYTHONUTF8 = '1'
python -m platformio run -d hardware/esp-mosaico/sdk-probe
python -m platformio run -d hardware/esp-mosaico/sdk-probe -e esp_mosaico_idf_nimble_probe
```

## Physical acceptance

1. Confirm CoreBoard v1.2, back up NOR, preserve NAND and verify the factory
   recovery procedure before replacing firmware.
2. Check display color/orientation, touch accuracy, page changes and the
   function button. Exercise repeated taps, drags and clock return gestures.
3. Verify native Wi-Fi/Bluetooth reception and coexistence, then the supported
   survey tools and file output.
4. Check speaker levels, recording/playback, battery readings, haptics, IMU
   and both magnetometers.
5. Test NAND file persistence, USB CDC transfer/reconnect, ROM recovery and
   USB/saved-Wi-Fi time synchronization.
6. With storage idle, test power-off on battery and its safe return while USB
   remains connected. Confirm logs resume after an unsuccessful shutdown.

The separate `bringup` target is a board diagnostic, not Dragon Detector's
release application. Its NAND mount check is read-write and must follow a
factory storage backup. It must stay out of public firmware manifests.

References:

- [ESP-Mosaico guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html)
- [Pinned vendor BSP](https://github.com/esp-mosaico/esp-mosaico-bsp/tree/72705d960806c6c0890d465ce2e617ac9ea5beba)
- [Factory firmware](https://mosaico.ai/en/firmware)
- [Iris application integration](https://github.com/esp-mosaico/esp-mosaico-utils/blob/main/mosaico-tools/docs/application-integration.md)
- [ESP-EMU 1.3.0](https://github.com/espressif/esp-emulator/releases/tag/v1.3.0)
