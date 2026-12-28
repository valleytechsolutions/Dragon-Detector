# Reference feature comparison · 0.13.17

**Experimental Elecrow addition (0.13.20):** CrowPanel 2.1 Rotary includes the full 480 px interface, touch and rotary navigation, USB/saved-Wi-Fi clock setup and internal capture storage. No SD, speaker or external RTC is configured. Physical testing is pending. [Port details](ELECROW-ROTARY-21.md).

**0.13.21 beta:** the non-C Waveshare AMOLED 1.75 adds SD-first recon storage,
32 MiB capture streaming, larger surveys and 8-hour / 64 MiB SD recon sessions.
The separate 1.75-G LC76G build adds exclusive passive Wi-Fi/BLE wardriving and
WiGLE CSV. The owner reports the prior base profile worked; new behavior awaits
physical tests. [Capabilities and limits](WAVESHARE-AMOLED-175.md).

This is a feature audit, not a claim that Dragon Detector is an official port or has identical behavior. The original application remains MIT. Reference firmware is not silently linked into it. [Credits and exact source revisions](../CREDITS.md) · [Measured hardware checks](VALIDATION.md).

## AMOLED feature parity across boards

The v0.13.17 source audit confirms that Waveshare AMOLED, M5Stack StopWatch, Spotpear and Seeed XIAO Round already share the full UI, 34 built-in themes, 32 built-in logo watch faces, stopwatch/locksport timers, notebook, Hunt, mode launcher and lab workflows below. StopWatch now also matches the AMOLED’s 2 MiB capture buffer and 2 MiB recon session limit. The physical controls, audio, RTC and SD support follow each board's hardware; capture and session limits are intentionally smaller where memory or storage is smaller.

| Profile | Capture buffer | Recon session limit |
|---|---:|---:|
| Waveshare 1.75C | 2 MiB | 2 MiB |
| Waveshare 1.43C | 1 MiB | 256 KiB |
| Waveshare 1.75 / 1.75-G beta with SD | 64 KiB queue / 32 MiB segments | 64 MiB / 8 hours |
| Waveshare 1.75 / 1.75-G without SD | 2 MiB RAM | 2 MiB |
| Seeed Watcher beta with SD | 64 KiB queue / 32 MiB segments | 64 MiB / 8 hours |
| Seeed Watcher without SD | 2 MiB RAM | 2 MiB |
| M5Stack StopWatch | 2 MiB | 2 MiB |
| Spotpear | 1 MiB | 256 KiB |
| Seeed XIAO Round | 512 KiB | 256 KiB |
| Waveshare Lite | No recorder | No session UI |

Lite shares detection and all 34 built-in BOOT-selectable themes. It adds compact clock, timing, signal and diagnostic pages. Its 2 MiB PSRAM and single BOOT control still exclude the full touch UI, badge, recorder and active labs. All profiles enforce the current application and storage limits. [Exact budgets](FLASH-BUDGET.md) · [Hardware capabilities](HARDWARE.md).

All five also accept one optional [personal logo theme](CUSTOM-THEME.md) from the web flasher. It remains hidden until installed.

## Marauder: all four full boards

| Reference workflow | Dragon Detector entry / extent |
|---|---|
| AP, station and combined surveys | Radio tools → Survey / select network; live AP/client tables and explicit fresh selection |
| Beacon, probe, raw, deauth, EAPOL/PMKID, SAE and Pwnagotchi sniffing | Capture filters; Radiotap PCAP; traffic/message counters; probe inventory |
| Packet/channel analyzer | Existing Activity and Channel monitor; Wi-Fi statistics |
| Signal monitor / fox hunt / MAC tracking | Existing per-contact Hunt, relative RSSI trace, peak/trend and watch list |
| Flock, Flipper, Meta, AirTag, iBeacon and Remote ID scanners | Shared radar classifiers, family filters, focused modes and history; evidence quality is shown |
| Beacon lists/random/Rickroll, AP clone, probe/authentication, deauth/disassociation | 29-tool transmitter with selected targets and bounded rates; interactive sessions stop on Stop or exit; USB and recipe runs retain explicit durations |
| Bad message, association sleep, SAE commit, CSA, quiet | Existing bounded builders and selected-AP/client workflows; driver acceptance is not proof of effect |
| Evil Portal / KARMA | Local portal, captive DNS, optional HTML, explicit recent probe-SSID selection, bounded submission log; no Internet proxy or automatic disconnect step |
| Apple/Samsung/Google/Windows/Flipper/mixed BLE advertisement tests | Interactive BLE transmitter sessions with Stop/exit; USB and recipe runs retain explicit durations |
| AirTag identity replay | BLE Lab legacy advertisement replay; optional random-static identity only; no keys or rotating-identity cryptography |
| Find My Beeper | Direct, selected AirTag/FMNA/DULT request under Attacks → BLE attacks; response handling and cleanup; actual AirTag beep confirmed on 1.75C |
| Spoof iBeacon | Configurable UUID, major/minor and measured power; selected-advertisement field copy; stable configured payload |
| CSI motion monitor | Experimental **Room motion** mode with the model ported from Marauder's MIT `CsiMotionModel` (amplitude, decorrelation and phase features), tone mask, Hampel spike rejection, STILL / MOTION / HOLD / LOW DATA, placement margin, PHY traffic diagnosis, detector-moved heuristic, 120-point CSV and last 12 motion intervals. Passive only; no occupancy, count, position or through-wall claim |
| Save/load SSIDs, custom HTML, capture browser | Recon flash playlist/template/capture library; checked browser download and individual deletion |
| Recon missions / desktop tool | Named sessions with independently encoded RCN1/PRB1/REL1 files and checked ZIP download; no GPS fix. External desktop integration is not yet tested |
| Join / saved network profiles / IP ping scan | Connected network: eight explicit profiles, DHCP/IP/gateway/DNS, gateway ping, at most 254 local-subnet addresses, CSV; optional saved-Wi-Fi clock recovery; ordinary reconnection remains explicit |
| Save/load AP lists, arbitrary source-MAC configuration, command scripts | Historical AP CSV save/load/export, volatile source-MAC configuration and reviewed bounded recipes. Archives cannot be loaded as fresh target observations |
| USB BadUSB / DuckyScript | One-shot USB keyboard mode on native-USB boards (not Waveshare Lite or Watcher), started and run on the device; DuckyScript subset, US layout. [BadUSB](BADUSB.md) |
| GPS wardriving / WiGLE / NMEA | 1.75-G beta only: LC76G, exclusive passive Wi-Fi/BLE, checked fixes, SD WiGLE CSV. Physical validation pending; Remote ID coordinates remain separate data |
| 5/6 GHz, Bluetooth Classic, external NRF24 | Not provided by the ESP32-S3 radio / current board profile |

## ChimeraBLE: independently implemented BLE Lab

| Workflow | Status / boundary |
|---|---|
| Advertisement inspection, address types, RSSI and protocol hints | Available; common assigned UUID/company labels and 40,333 IEEE MA-L prefixes; not a complete Bluetooth company-ID or MA-M/MA-S database |
| GATT discovery, service/characteristic/descriptor values | Available; 16 services / 64 characteristics / 128 attributes / 512-byte values; partial/error markers |
| Read/write/write-no-response, subscribe/unsubscribe, MTU | Available; requests obey advertised properties and peer access controls |
| Pairing, passkey, numeric comparison, bonds | Explicit opt-in policy and user input; no implicit PIN, automatic unseen approval or key cloning |
| HID Report Map | Bounded field/usage parser and semantic keyboard, mouse and consumer decoding. Unsupported maps/values retain raw evidence; no HID injection |
| Save/load/list/delete/compare clones | DDG1 profiles with CRC and atomic file saves |
| Peripheral emulation | Application GATT services and initial values, readable descriptors and legacy adverts; local writes/notifications. Proprietary behavior is not recreated |
| Live events and export | Bounded local event ring, rotating CSV logs and checked USB export. Chimera's JSON command/event schema is not implemented |
| Transparent relay / MITM | Cached-read GATT bridge forwards writes and notifications; not a transparent ATT proxy, identity clone or pairing bypass |

## SquachWatch and Unified Blue detection

All **158 table facts** from the pinned SquachWatch revision have parser and radar-visibility fixtures: 110 address patterns, 25 service IDs, eight company IDs, seven names and eight SSID prefixes. Runtime fixtures also cover BWCDEVICE/BodyWorn, Flock names/composites, Apple Find My/pairing forms, iBeacon, Remote ID and traffic anomalies. [Ledger and evidence limits](COVERAGE-AUDIT.md).

AXEOFF's company/service/address/UUID compatibility paths, priority receive capacity, first-hit alert treatment and distinctive hunt audio remain covered by dedicated regression tests. Eight listening modes provide the focused radar/survey workflows inspired by Unified Blue. New body-camera vendor and BWC payload clues also receive the reserved queue path. No signature or OUI proves malicious activity, camera recording, operator identity or a precise model.

SquachWatch pets/games/chat and social systems remain outside the user's detector scope. The five boards share recognition logic; the BLE/portal/CSI lab now runs on all four full boards. Firmware builds and signature fixtures do not substitute for a field trial against every physical product.

## Shared features

Waveshare AMOLED, M5Stack StopWatch, Spotpear and XIAO Round share the passive Recon Notebook: full bounded advertisements, common protocol metadata, probe-request inventory, protocol counters and CSV. Hunt now preserves both radios and a complete Wi-Fi sweep, including under delayed rendering. Normal USB badge/history/SD transfers cooperate with detection. All four full boards expose the 29-format toolkit in 0.13. [Details](RECON-NOTEBOOK.md).

| Shared radar feature | Full boards | Waveshare Lite | M5Stack Dial |
|---|---|---|---|
| [BLE radios near](RADAR-AND-ACTIVITY.md#ble-radios-near): count of BLE addresses heard at a strong level; not people, not a distance, no alert or log | Radar line, Radio activity text, Settings on/off and level, USB `radar near` | Radar line, USB `radar near` only | Radar line, USB `radar near` only |

The [budget report](FLASH-BUDGET.md) separates app slots, OTA allocation and user storage. The unsupported/unimplemented rows above remain explicit work or hardware limits.

The [0.13 guide](RECON-013.md) documents session, recipe, archive, HID and bridge limits. BadUSB keyboard scripts are described in [BadUSB](BADUSB.md). Chimera JSON protocol compatibility remains unimplemented; unsupported radio bands and external GPS require different hardware.

### Clock and Lite expansion · 0.13.9

All four full boards now support opt-in saved-Wi-Fi time recovery. Lite adds a compact themed analog/digital clock, stopwatch/locksport timer, signal inspector and diagnostics, preserving passive reception. Its 2 MiB PSRAM and lack of touch still exclude the full-board labs and UI. Lossless logos recover flash capacity; storage limits remain enforced. See [Lite controls](WAVESHARE-LITE.md) and [Spotpear clock setup](SPOTPEAR-CLOCK.md).


## Seeed SenseCAP Watcher beta

The `watcher` environment targets 412×412, 32 MB flash and 8 MB PSRAM with full-board software, touch/rotary controls, RTC, speaker and FAT32 SD. Optional UART AT6668 GPS support uses expansion GPIO19/20, not the shared I²C Grove socket. Camera, microphone recording and Himax AI are not enabled. [Setup, wiring and current physical validation](SEEED-WATCHER.md).

## Waveshare LCD 1.85B · 0.14.1

This full profile shares the detector, radio tools, BLE Lab, themes, badge and timing workflows. It has a 360 px touch LCD, 8 MB PSRAM, RTC, speaker and four-bit SDMMC. Supported recon files prefer SD. GPS is an optional external UART receiver, off by default, and its Wardrive entry requires recent valid NMEA. PWR is a hardware power button, not a second programmable input. [Setup and physical validation](WAVESHARE-LCD-185B.md).

## Waveshare AMOLED 1.43C · 0.14.7

This full profile shares the detector, radio tools, BLE Lab, themes, badge and timing workflows on a 466 px touch AMOLED with 8 MB PSRAM. Its 8 MB flash gives 3.94 MiB of internal storage, so captures are limited to 1 MiB and recon sessions to 256 KiB. There is no SD slot, RTC or GPS: saved files download over USB, and the clock needs USB or saved-Wi-Fi recovery after power loss. Sound needs a speaker on the board's connector. BOOT navigates and runs the timer; PWR is a hardware power button. [Setup and physical validation](WAVESHARE-AMOLED-143C.md).

## Wardriving node modes · unreleased

| Node mode | Full boards | Waveshare Lite | M5Stack Dial |
|---|---|---|---|
| [BISCUIT NODE](NODE-MODES.md): scan-only node for a Biscuit in Extended mode; sends Wi-Fi only, 2.4 GHz channels 1 to 11; the Biscuit adds the position | Tools → Modes; tap EXIT then CONFIRM, or, where the board reports a hold (1.75C, 1.85B and 1.43C BOOT, CrowPanel 2.1 and Watcher knob), hold, then hold again or tap CONFIRM within 5 s; quick presses never leave; USB `node biscuit` | No Tools menu: Hold BOOT to the MODES page; Tap picks, Double tap starts; on the node screen Hold, then Hold again within 5 s, leaves; USB `node biscuit` | Menu → Tools → Modes; tap EXIT then CONFIRM, or hold the front button twice within 5 s; taps and double presses never leave; USB `node biscuit` |
| [JCMK Node](NODE-MODES.md): scan-only node for a JustCallMeKoko ESP32 Dual Band Wardriver core or a Piglet acting as one; sends Wi-Fi and Bluetooth LE (Wi-Fi only to a Piglet); scans 2.4 GHz channels 1 to 11, and a JCMK core leaves it out of its channel split; the core adds the position; optional ESP-NOW encryption, which a Piglet does not have | Tools → Modes; same exit; USB `node jcmk` | MODES page, same controls; USB `node jcmk` | Menu → Tools → Modes; same exit; USB `node jcmk` |

While a node runs, the board does nothing else: detection, alerts, audio and the other radio tools pause until it stops. The node has no GPS of its own and saves nothing on the board. The protocol is covered by native tests against simulated cores. BISCUIT NODE has run with a real Biscuit on a Waveshare 1.75C; JCMK Node and the other boards are not yet verified on hardware.
