# M5Stack Chain Captain C160

Dragon Detector 0.14.13 for the Chain Captain uses its 240 × 240 square display, PREV/NEXT/OK buttons, speaker and RX8130CE clock. The ESP32-S3R8 has 16 MB flash and 8 MB PSRAM. There is no touch screen or microSD slot; badges, settings and saved files use internal storage.

The shared firmware includes the radar, built-in themes, personal theme, badge, clocks, locksport timers, radio tools, BLE Lab and Biscuit/JCMK node modes. This initial Captain release has passed display, button navigation, passive Wi-Fi/BLE reception, USB clock setup, RGB matrix and buzzer checks. Battery-backed clock retention and node pairing on Captain still need physical testing. Microphone, IMU and infrared applications are not enabled in this port.

## Install

1. Select **M5Stack Chain Captain C160** in the [web flasher](https://valleytech-dragon-detector.pages.dev/#install).
2. Choose **Fresh install** when replacing the factory demo or another firmware. This initializes internal storage and replaces saved files. **Update** preserves files on this exact Captain profile, version 0.14.13 or newer.
3. Connect with a USB data cable. If necessary, hold the separate power button until its green indicator blinks to enter download mode.
4. Leave automatic clock setup enabled. After installation, the flasher sets and verifies the date, time and local offset.

Only use Captain firmware on C160. The StopWatch and Dial have different hardware. No SD resource download is needed.

[Download the Captain firmware ZIP and checksums](https://valleytech-dragon-detector.pages.dev/firmware/chain_captain/dragon-detector-chain_captain.zip) · [Combined factory BIN, offset 0x0](https://valleytech-dragon-detector.pages.dev/firmware/chain_captain/factory-0x0.bin) · [SHA-256](https://valleytech-dragon-detector.pages.dev/firmware/chain_captain/SHA256SUMS.txt)

## Controls

- **PREV / NEXT:** move between controls. On the clock, change faces.
- **OK:** select. In a value editor, press to enter or leave editing; PREV/NEXT change the value.
- **Hold OK for 0.8 seconds:** return to radar; from radar, open the menu. An active node mode requests its normal exit first.
- **PWR:** the separate button remains managed by the board's power controller.

## Animated Chain alerts

Connect **Chain RGB U218** and **Chain Buzzer U224** to the right-hand **Chain / Port B** socket using Chain Bridge connectors. Their arrows should point away from Captain toward the modules. Connect them with power off, then start the board. Settings → Chain modules reports discovery and provides brightness and output previews.

Every named detection family has its own animated 8 × 8 symbol. Axon/body-camera alerts alternate red and blue light bars. Camera and license-plate indicators sweep, trackers orbit or pulse, drone propellers spin, Nyanbox adds a moving rainbow, and the face indicators blink. All 25 named detection indicators move; ordinary unclassified Wi-Fi/Bluetooth contacts leave the matrix dark.

Animations run for five seconds with a 15-second repeat cooldown per family. Axon indications take priority over lower-priority alerts. The matrix follows Dragon Detector's classification and filters; a pattern alone is not independent proof of a device's identity.

Brightness defaults to 25%, with Off, 10%, 25% and 50% settings. The external buzzer follows the existing sound and volume settings; the built-in speaker is the fallback when no Chain buzzer is present. Quiet mode silences the outputs and clears the matrix. Clock and timer standby also clears detection indications. Manual previews work without starting a scan.

## Time and storage

Use Clock sync in the web flasher to set the clock over USB, or use the separate Time and Date settings on the device. Battery retention depends on the RTC retaining power; it has not yet been physically verified on this Captain build. Download internal files before choosing Fresh install.

[Captain product page](https://shop.m5stack.com/products/chain-captain-dev-kit-esp32-s3) · [M5Stack Captain documentation](https://docs.m5stack.com/en/chain/Chain_Captain) · [RGB module](https://docs.m5stack.com/en/chain/Chain_RGB) · [Buzzer module](https://docs.m5stack.com/en/chain/Chain_Buzzer)
