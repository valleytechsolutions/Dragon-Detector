# M5Stack Chain Captain C160

Development target: `chain_captain`. Display, buttons, Wi-Fi/BLE reception, RTC synchronization and attached Chain modules have passed initial hardware checks. Full feature and battery-retention acceptance is still in progress.

ESP32-S3R8, 16 MB flash, 8 MB PSRAM, 240 x 240 JD9853A LCD, three buttons, RX8130CE RTC and an 800 mAh battery. This board has no touchscreen or microSD slot. The target builds the shared Dragon Detector application with its existing radio tools, BLE Lab, node modes, badge, clocks and timers. Storage uses internal LittleFS. The microphone, IMU and IR applications are not enabled in this first port.

## Controls

- PREV/NEXT move focus; OK selects. In a value editor, OK enters or leaves editing and PREV/NEXT change the value.
- Hold OK for 0.8 seconds to return to radar. Holding OK on radar opens the menu.
- On the clock, PREV/NEXT change faces and OK opens the menu.
- A running node consumes ordinary navigation; hold OK to request its normal exit.
- The separate PWR button remains managed by M5Stack's power controller.

## Chain RGB U218 and Chain Buzzer U224

Connect the dedicated modules through Chain Bridge, with its arrow pointing away from Captain. Connect modules while powered off for the first test. The firmware identifies RGB and buzzer modules by their reported type and leaves unknown module types alone. Up to 16 Chain addresses are inspected. Either module order is supported by discovery but still needs a physical check.

Each named detection family has a distinct animated 8 x 8 symbol and color. Axon/body-camera alerts alternate red and blue light bars every 350 ms. Other effects update at eight frames per second: camera and card scans, lens highlights, blinking faces, rainbow cat accents, tracker motion, rotating compass and border lights, expanding signal waves, spinning drone propellers, alternating towers and a double-beat heart. Ordinary unclassified Wi-Fi/Bluetooth contacts do not light the matrix. Symbols last five seconds, repeat indications have a 15-second per-family cooldown, and a lower-priority indication cannot replace an Axon indication. Existing detector filters and notification deduplication run before the module alert; the matrix reflects the detector classification rather than independently confirming a device's identity.

| Detection family | Matrix pattern | Preview key |
| --- | --- | --- |
| Axon / body cameras | Alternating red / blue police lights | `axon` |
| Flock | Red roadside camera | `flock` |
| ALPR vendor | Scarlet license plate | `alpr` |
| Camera vendor | Gold camera | `camera` |
| Ring | Azure doorbell | `ring` |
| Camera glasses | Ice-blue glasses | `meta` |
| Find My / DULT | Cyan location pin | `tracker` |
| Samsung SmartTag | Blue key tag | `smarttag` |
| Google Find Hub | Green compass | `google` |
| Tile | Violet tile | `tile` |
| iBeacon | Aqua beacon | `ibeacon` |
| Drone / Remote ID | Lime quadcopter | `drone` |
| Serial module | Magenta card | `skimmer` |
| Pineapple | Yellow pineapple | `pineapple` |
| Pwnagotchi | Mint face | `pwnagotchi` |
| Nyanbox | Pink cat | `nyanbox` |
| HaleHound | Orange hound | `halehound` |
| Flipper | Tangerine dolphin | `flipper` |
| Biscuit | Warm-white biscuit | `biscuit` |
| Raven / acoustic sensors | Amber sound waves | `raven` |
| Disconnect burst | Coral broken link | `deauth` |
| SSID conflict | Fuchsia twin towers | `eviltwin` |
| BLE advertisement burst | Periwinkle burst | `blespam` |
| Dragon fox training beacon | Orange fox | `fox` |
| Adult device (when enabled) | Rose heart | `adult` |

The buzzer receives the existing alert tones, volume and sound preferences. The built-in speaker is the fallback when no buzzer is discovered. Quiet mode silences both and clears the matrix. Clock/timer radio standby clears detection indications. Explicit output previews remain available without starting a scan. Matrix brightness defaults to 25% and is limited to 50%; Settings > Chain modules offers Off, 10%, 25% and 50%.

USB diagnostic commands:

```text
chain status
chain rescan
chain brightness 25
chain test axon
chain test tracker
chain test drone
```

Use `chain test <preview key>` for any pattern in the table. The preview commands exercise the outputs only; they do not create detector contacts or prove radio classification. Output processing runs in a separate bounded UART worker so an absent module does not hold up UI rendering. Discovery uses enumeration directly without requiring a heartbeat response. Short tones expire rather than playing late after a reconnect.

## Hardware mapping

| Function | Connection |
| --- | --- |
| OK / PREV / NEXT | GPIO 1 / 4 / 5 |
| LCD SCLK / MOSI / CS / DC | GPIO 15 / 16 / 45 / 46 |
| LCD reset / backlight / supply | M5IOE1 G1 / G11 / G12 |
| Internal I2C SDA / SCL | GPIO 3 / 2 |
| Chain RX / TX | GPIO 17 / 18, 115200 8N1 |
| Chain power | M5PM1 boost + G3, M5IOE1 G4 boost path |
| RX8130CE RTC | I2C 0x32, always-on 3V3_L0 rail |
| ES8311 codec | I2C 0x18; MCLK 40, BCLK 38, LRCLK 41, output 42, input 39 |
| Amplifier enable | GPIO 21 |

Display, power, buttons and speaker use the pinned official M5Unified/M5GFX drivers. Chain uses the pinned M5Chain protocol library. RTC writes and readback use UTC; the existing clock controls and USB synchronization apply the selected local offset. Retention still requires a charged battery and physical verification.

## Build and installation

```text
python -m platformio run -e chain_captain
python tools/test_chain_captain.py
python tools/test_chain_transport.py
python tools/test_chain_rtc.py
python tools/render_waveshare206.py --board chain_captain
python tools/build_release.py --board chain_captain --skip-build
```

The release tool only includes this target when explicitly selected. It creates a development-labeled board ZIP, segmented factory/update manifests, checksums and a merged factory image. The web flasher carries this separately packaged Captain build. The factory image is specific to C160; do not use a StopWatch or Dial image on Captain. Back up the original 16 MB flash before the first installation. Factory installation initializes the firmware filesystem; subsequent same-profile updates preserve it and NVS.

First hardware acceptance must cover display colors and position, all three buttons, radar and target details, Wi-Fi/BLE reception, clock synchronization and battery retention, RGB icons/brightness, buzzer/quiet mode, power cycling and module reconnects. Check node pairing separately with the intended core. A successful build or host test is not a physical pass.

References: [Captain](https://docs.m5stack.com/en/chain/Chain_Captain), [RGB U218](https://docs.m5stack.com/en/chain/Chain_RGB), [Buzzer U224](https://docs.m5stack.com/en/chain/Chain_Buzzer). Dependency revisions and notices are in `third_party/m5stack-chain/`.
