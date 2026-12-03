<p align="center"><img src="media/branding/dragon-detector.png" width="220" alt="Dragon Detector"></p>

# Dragon Detector

Wi-Fi and Bluetooth detection, signal tracking, and logo watch faces for ESP32-S3 displays.

[![Open Web Flasher](https://img.shields.io/badge/OPEN_WEB_FLASHER-Install_Dragon_Detector-167c4b?style=for-the-badge)](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/)

**[Open the web flasher →](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/)**
Use desktop Chrome or Edge, connect your board with a USB data cable, and choose
the exact hardware model. This installer uses the published firmware packages from
[this repository's GitHub Releases](https://github.com/valleytechsolutions/Dragon-Detector/releases)
and verifies their checksums. It also sets and verifies the device clock over USB.

[Website flasher](https://valleytechsolutions.tech/pages/dragon-detector) · [Badge Studio](https://valleytech-dragon-detector.pages.dev/#studio) · [Theme Creator](https://valleytech-dragon-detector.pages.dev/#theme-studio)

The website embeds the same release installer. Badge and personal-theme uploads
are separate steps after installation. The [original GitHub Pages address](https://valleytechsolutions.github.io/Dragon-Detector/)
forwards installation links to this release flasher and keeps editor and guide
links working. P4 and separate beta installers remain on the
[companion site](https://valleytech-dragon-detector.pages.dev/#install). [Hosting details](docs/HOSTING-STATUS.md).

[**Install firmware**](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/) · [Latest release](docs/RELEASE-0.14.13.md) · [User guides](docs/GUI.md) · [Clock setup](docs/CLOCK-SETUP.md)

**0.14.13 · Waveshare AMOLED 2.06:** Native rectangular radar and full-screen clocks retain themed sweeps, artwork and hands. Menus, timers and node screens adapt to portrait and landscape. The full application retains the existing Wi-Fi, Bluetooth, node and USB HID features. [Release notes](docs/RELEASE-0.14.13.md).

**0.14.11 · Waveshare 1.85B radar touch:** TARGETS and TOOLS have larger, higher touch areas. Both controls were checked on the device. The firmware for every other supported board is rebuilt from the same source, with the 0.14.10 scanned-network selector and radio updates. [Release notes](docs/RELEASE-0.14.11.md).

**0.14.10 · Scanned-network selection and Marauder updates:** On full-interface boards, choose a live scanned AP from the Wi-Fi attacks menu before opening a test. Open Wi-Fi beacons, random beacon identity handling and busy transmit queues follow reviewed ESP32 Marauder develop behavior. SD-capable boards add framed serial file transfer; 1.85B touch response is improved. [Release notes](docs/RELEASE-0.14.10.md).

**0.14.8 · Wardriving node modes and a sleeker radar, on every board:** Tools → Modes now starts with **BISCUIT NODE** and **JCMK Node**, which turn the detector into a scan-only Wi-Fi node for a Biscuit or a JustCallMeKoko wardriving core. BISCUIT NODE waits for the Biscuit wardrive to start and scans until it ends; quick button presses never leave a node. On the full boards the radar gets a gold and cyan Valleytech look, redraws less per frame and loses fewer readings. [Node modes](docs/NODE-MODES.md) · [Release notes](docs/RELEASE-0.14.8.md).

**Waveshare AMOLED 1.43C · 0.14.7:** New profile for the 8 MB **ESP32-S3-Touch-AMOLED-1.43C**: the full 466 px touch interface, BOOT-button navigation, a speaker connector and a battery estimate from cell voltage. It has no SD slot, RTC or GPS, and it does not fit the plain 1.43 or 1.43-B. Pre-release builds have been installed and started on one board; the picture, touch, buttons and sound await confirmation. [Setup and buttons](docs/WAVESHARE-AMOLED-143C.md) · [Release notes](docs/RELEASE-0.14.7.md).

**Waveshare AMOLED 1.75C · 0.14.6:** Hold the smaller BOOT button for two seconds and release to sleep while the clock keeps ticking; short-press the larger PWR button to wake. The display and radios turn off during sleep. The four-screen cycle and stopwatch buttons are unchanged. [Controls and release notes](docs/RELEASE-0.14.6.md).

**M5Stack Dial v1.1:** [Version 0.13.27](docs/M5STACK-DIAL.md) adds ring navigation, touch menus, radar dot actions and separate Time/Date settings. Display, controls and RTC restart checks passed on Dial v1.1. See the guide for the compact profile’s feature limits; original K130 remains untested.

## Radar controls and repeating Find My Beeper · 0.13.22

Press a dot for immediate selection, then tap its summary or double-tap for details.
Device shades are distinct within their type's color range; AirTags stay low priority.
Find My Beeper can repeat one selected tracker or **Beep All**, with a visible **Stop**
control, sequential requests and per-device results. [Instructions](docs/RELEASE-0.13.22.md)
· [Validation](docs/VALIDATION-0.13.22.md).

## LILYGO AMOLED 1.75 · beta profile

The round **H0175Y003AM 1.75-inch** model now has its own installer profile. Its display/touch pins and flash layout match the owner's tested 0.13.20 binary. The current build adds validated PCF8563 RTC saves and SPI-card support; new shutdown retention and SD behavior still need physical tests. [Installation, RTC backup and SD instructions](docs/LILYGO-AMOLED-175.md). This profile does not cover the rectangular 1.64-inch or 1.43-inch panels.

## Elecrow CrowPanel 2.1 Rotary · experimental port

A native 480 × 480 stationary profile with touch and rotary controls: turn to highlight, press to select, and hold to return home. Internal storage replaces SD functions; time synchronizes over USB or a saved Wi-Fi network. Display centering, ring navigation, scanning and clock/timer operation have passed initial hardware checks. [Installation and controls](docs/ELECROW-ROTARY-21.md).

## Waveshare AMOLED 1.75 / 1.75-G · 0.13.40 development

The tested non-C baseline now has SD-first profiles, events, captures and surveys,
plus a separate LC76G GPS build for Wi-Fi/BLE wardriving and WiGLE CSV.
Tap a dot for its summary; double-tap for details, Hunt and BLE/GATT tools.
Both boards now have verified physical Wi-Fi/BLE SD captures. The GPS model adds
a direct Start Wardrive button, live counters and save-before-exit controls.
The receiver acquired a fix with its antenna outside, and 6,701 located CSV rows
passed SD readback checks. The GPS build adds explicit WiGLE/WDGoWars uploads
configured on SD; live authenticated service imports and moving routes remain
unverified. No mandatory SD pack is needed. This local development build
has not replaced the public flasher release.
The standard 1.75 now offers optional external UART GPS under **SYSTEM → GPS
setup**, disabled until configured. Both variants can recover an unset clock
from a fresh GPS fix; RTC retention during power-off requires a battery supply.
[External GPS wiring](docs/EXTERNAL-GPS-AMOLED175.md).
[Hardware guide](docs/WAVESHARE-AMOLED-175.md) · [RTC / external GPS validation](docs/VALIDATION-0.13.40.md) · [Located wardrive validation](docs/VALIDATION-0.13.39.md).

## Clock and timer power saving

On every board, the clock and stopwatch/Locksport Timer pause background Wi-Fi and Bluetooth scanning. Lap history and time/date settings also stay paused. Return to the radar or other tools to resume scanning; a running timer keeps counting in the background. Previously configured Wi-Fi clock recovery may briefly connect for time synchronization. See [power-saving behavior](docs/CLOCK-POWER.md).

## Personal themes

Build your own clock, radar and counter in the [Custom theme tab](https://valleytech-dragon-detector.pages.dev/#theme-studio). Add a logo, choose colors, hands and numerals, and enable locksport controls. The personal slot appears on the device only after you explicitly install a design. [Creator guide](docs/CUSTOM-THEME.md).

## Install

1. Open the [web flasher](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/) in desktop Chrome or Edge and connect your board with a USB data cable.
2. Select the exact board. Use **Update Dragon Detector · preserve saved data** for a compatible installation, or **Fresh installation · erase saved data** for a new board. Fresh install replaces saved files and settings.
3. Choose **Connect & install** and keep USB connected until installation and automatic date/time verification finish.

[Installation and recovery](docs/FLASHING.md) · [M5Burner package](docs/M5BURNER.md) · [Firmware downloads and checksums](https://github.com/valleytechsolutions/Dragon-Detector/releases)

## Supported hardware

Some store links are affiliate links. Purchases through them may earn Valleytech a commission.

| Board | Display | Controls and peripherals | Get the hardware |
|---|---|---|---|
| **Waveshare ESP32-S3-Touch-LCD-1.85B** | 360 × 360 LCD | Touch, BOOT/PWR, RTC, speaker, microSD; optional external UART GPS, off by default · [setup](docs/WAVESHARE-LCD-185B.md) | [Waveshare](https://www.waveshare.com/esp32-s3-touch-lcd-1.85b.htm?&aff_id=122099) |
| **Waveshare ESP32-S3-Touch-AMOLED-1.75C** | 466 × 466 AMOLED | Touch, BOOT/PWR, 32 MB flash; choose the **C** model | [Waveshare](https://www.waveshare.com/esp32-s3-touch-amoled-1.75c.htm?&aff_id=122099) |
| **Waveshare ESP32-P4 Knob AMOLED 1.75X · Beta** | 466 × 466 AMOLED | Rotary launcher, touch, 32 MB flash, microSD, audio, Biscuit/JCMK node modes | [Board guide](docs/WAVESHARE-P4-KNOB-175.md) · [P4 flasher](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/?board=waveshare_p4_knob) |
| **Waveshare ESP32-S3-Touch-AMOLED-1.43C** | 466 × 466 AMOLED | Touch, BOOT navigation, speaker connector, battery estimate, 8 MB flash; choose the **C** model · [setup](docs/WAVESHARE-AMOLED-143C.md) | [Waveshare](https://www.waveshare.com/esp32-s3-touch-amoled-1.43c.htm?&aff_id=122099) |
| **Waveshare ESP32-S3-Touch-AMOLED-1.75 · SD beta** | 466 × 466 AMOLED | Touch, BOOT/PWR, RTC, microSD, 16 MB flash; select **Standard version** | [Waveshare](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm?&aff_id=122099) |
| **Waveshare ESP32-S3-Touch-AMOLED-1.75-G · GPS beta** | 466 × 466 AMOLED | RTC, microSD, onboard LC76G GPS; select **GPS version** | [Waveshare · choose GPS](https://www.waveshare.com/esp32-s3-touch-amoled-1.75.htm?&aff_id=122099) |
| **M5Stack StopWatch C152** | 466 × 466 AMOLED | Touch, yellow/blue buttons, RTC, speaker, haptics, 16 MB flash | [M5Stack](https://shop.m5stack.com/products/m5stack-stopwatch-dev-kit-esp32-s3?ref=marvvxzb&variant=48862593515777) |
| **Elecrow CrowPanel 2.1 Rotary · Experimental** | 480 × 480 IPS | Touch, rotary ring and press, 16 MB flash; V1.0 board | [Elecrow](https://www.elecrow.com/crowpanel-2-1inch-hmi-esp32-rotary-display-480-480-ips-round-touch-knob-screen.html) |
| **LILYGO T-Display-S3 AMOLED 1.75 · Beta** | 466 × 466 round AMOLED | H0175Y003AM panel, touch, PCF8563 RTC, microSD, 16 MB flash; choose **1.75-inch** | [LILYGO · select 1.75-inch](https://lilygo.cc/en-us/products/t-display-s3-amoled-1-64) |
| **Seeed SenseCAP Watcher · Beta** | 412 × 412 LCD | Touch, rotary knob/click, RTC, speaker, microSD, 32 MB flash, 8 MB PSRAM; external UART GPS support | [Setup and wiring](docs/SEEED-WATCHER.md) |
| **Spotpear / Guition JC3636W518** | 360 × 360 LCD | Touch, optional microSD, 16 MB flash; match the board model | [Spotpear](https://spotpear.com/shop/EPS32-S3R8-1.8inch-360x360-Round-LCD-Display-WIFI-Secondary-TouchScreen-AIDA64-Arduino-LVGL-WirelessAida64-Wireless-Power-Video-Electronic-Photo-Frame-MP3/EPS32-S3-1.8inch-Touch-LCD-360-Aida64.html) |
| **Seeed XIAO ESP32-S3 + Round Display** | 240 × 240 LCD | Touch, RTC, microSD, 8 MB flash; **both parts required** | [ESP32-S3 board](https://www.seeedstudio.com/XIAO-ESP32S3-p-5627.html?c_event_medium=search%3A%3Aresults&c_event_id=2529207033%3A%3Axiao+round+display&sensecap_affiliate=qV5RXdv&referring_service=link) + [Round Display](https://www.seeedstudio.com/1-28-Round-Touch-Display-for-Seeed-Studio-XIAO-ESP32.html?c_event_medium=search%3A%3Aresults_recommend&c_event_id=2529207033%3A%3Axiao+round+display&sensecap_affiliate=qV5RXdv&referring_service=link) |
| **Waveshare ESP32-S3-LCD-1.28 Lite** | 240 × 240 LCD | BOOT button, 16 MB flash; **non-touch** model | [Waveshare](https://www.waveshare.com/esp32-s3-lcd-1.28.htm) |

The eleven full profiles share the radar, 48 built-in themes, logo watch faces, timers, notebook, badge editor, radio tools, and BLE Lab. StopWatch and the Waveshare AMOLED 1.75 models support 2 MiB captures and 2 MiB recon sessions; the 8 MB AMOLED 1.43C has 1 MiB captures and 256 KiB sessions. Their total file storage differs.

Lite provides five button-operated pages: radar, clock, timer, signals, and diagnostics. It shares detection and all 48 built-in themes, with compact clocks. It does not include Badge Studio, audio, or active labs.

Firmware is board-specific. The Waveshare **1.43C**, **1.75C**, **1.75** and **1.75-G** each have a separate installer profile, and the 1.43C profile does not fit the plain 1.43 or 1.43-B. Non-C SD captures and GPS transport have passed bench checks; GPS routes still await field testing. Elecrow has passed initial checks on one unit. [Hardware guide](docs/HARDWARE.md) · [Feature comparison](docs/FEATURE-MATRIX.md) · [Tested hardware and limitations](docs/VALIDATION.md)

## Watcher beta

The Watcher port adds touch and rotary navigation, SD logging, optional manufacturer resources, RTC and speaker integration. External AT6668 GPS wiring is documented but GPS testing is deferred. Camera, microphone recording and Himax AI are not enabled. See the [Watcher guide](docs/SEEED-WATCHER.md) for installation, pin mapping and validation status.

## Radar and watches

| Valleytech | BWM | Dragon Ball radar |
|---|---|---|
| ![Valleytech clock](web/assets/watch-valleytech-0136.png) | ![BWM clock](web/assets/watch-bwm-0136.png) | ![Dragon Ball radar](web/assets/radar-dragon-01313.png) |

Choose a theme in **Settings → Theme & radar labels**. It applies to the radar, matching clock, menus, and dialogs. The Dragon Ball/BWM animation appears at power-on on every board. Swipe the clock to choose another watch face.

The collection includes maker, community, character, and locksport designs. [Browse the theme gallery](docs/THEMES.md) · [Watch controls](docs/STOPWATCH-CLOCK-ORIENTATION.md) · [Artwork credits](CREDITS.md)

## Locksport

| TOOOL | TOOOL Dark |
|---|---|
| ![TOOOL watch](web/assets/watch-toool-0136.png) | ![TOOOL Dark watch](web/assets/watch-toool-dark-0136.png) |
| ![TOOOL Locksport Timer](web/assets/timer-toool-0136.png) | ![TOOOL Dark Locksport Timer](web/assets/timer-toool-dark-0136.png) |

**START / PAUSE** controls the attempt, **SPLIT** records a milestone, and **OPEN** records the finish. The rim animates while counting and stops when paused. **LOG** holds the latest 50 splits until reset or reboot.

Images are firmware display captures. [Locksport gallery](https://valleytech-dragon-detector.pages.dev/#locksport)

## Tools

- **Detection and Hunt:** Wi-Fi/BLE signature matching, evidence labels, filtered signal strength, per-family alerts, watch/ignore rules, and local encounter history.
- **Recon:** surveys, protocol counters, packet captures, sessions, and CSV exports. [Recon guide](docs/RECON-013.md)
- **BLE Lab:** GATT inspection, explicit pairing, profile storage, emulation, and a cached-read bridge. [Capabilities and limits](docs/FEATURE-MATRIX.md)
- **Clock and timers:** analog/digital watches, stopwatch, locksport timing, and separate Time, Date, and Sync settings. USB sets local time and timezone. Devices without an external RTC need USB or configured Wi-Fi after complete power loss. [Clock setup](docs/CLOCK-SETUP.md)
- **BadUSB:** locally started USB keyboard scripts on native-USB S3 boards, with a script picker, preview and Stop control. Waveshare Lite and Watcher USB bridges are excluded. [Commands, uploads and USB recovery](docs/BADUSB.md)
- **Badge Studio:** prepare and upload your own artwork from the browser. [Open Studio](https://valleytech-dragon-detector.pages.dev/#studio)

Detection matches observable radio signatures; it does not establish intent, ownership, or recording state. Radar radius represents signal strength, and its angle is decorative. Silent devices, Bluetooth Classic, and 5/6 GHz Wi-Fi are outside coverage. [Detection evidence](docs/DETECTION.md)

## Development

[Build instructions](docs/BUILDING.md) · [Security](SECURITY.md) · [Release notes](https://github.com/valleytechsolutions/Dragon-Detector/releases)

| Directory | Contents |
|---|---|
| `firmware/` | Shared application and board adapters |
| `web/` | USB flasher, personal-theme creator, device tools, and Badge Studio |
| `tools/` | Build, packaging, and validation scripts |
| `tests/` | Native firmware and browser-module tests |
| `hardware/` | Board partitions and archived projects |
| `docs/` | Setup guides, architecture, and validation |

CI tests the firmware core and browser modules, builds all thirteen ESP32 profiles, and publishes matching firmware, manifests, and SHA-256 checksums. Historical projects under `hardware/` retain their original licenses and are not current update targets.

## Credits and license

Original application, web, and tooling code: [MIT](LICENSE), Your Pal Kal / Valleytech Custom Solutions. Dependencies, reference research, and supplied artwork retain their own rights and notices. [Attributions](CREDITS.md)

Dragon Detector is an independent project. Brand and character artwork does not imply affiliation or endorsement.

The Waveshare ESP32-S3-Touch-AMOLED-2.06 has an initial 0.14.9 port with physical validation pending. See the [hardware guide](docs/WAVESHARE-AMOLED-206.md).
