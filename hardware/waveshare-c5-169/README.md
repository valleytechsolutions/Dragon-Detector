# Waveshare ESP32-C5-Touch-LCD-1.69

Dragon Detector 0.14.13 with the December 2026 rectangular watch-face update. The original hardware port was tested on a physical C5; this updated build has passed compilation and rendering checks, with physical acceptance pending.

The board uses a 240 Ã— 280 ST7789V2 panel, CST816S touch controller, PCF85063 RTC, ES8311 codec, TCA9554 expander, and BQ27220 fuel gauge. It has 16 MB flash. The onboard USB interface is serial/JTAG; USB HID automation and BadUSB are excluded. There is no onboard microSD socket. Existing internal-flash storage is used by the badge, themes, profiles, and saved captures.

The full firmware source set is compiled, including Modes, BLE Lab, radio tools, node modes, and Room Motion. A successful build does not establish physical operation of each feature.

## Wiring

| Peripheral | Pins |
| --- | --- |
| LCD | SCLK23, MOSI7, CS27, DC24; backlight26 |
| LCD viewport | 240 Ã— 280, ST7789 row offset20 |
| IÂ²C | SDA8, SCL9 |
| Touch | Address0x15, interrupt5, reset on expander P1 |
| RTC | Address0x51, calendar starts at register4 |
| Audio | MCLK0, BCLK1, WS3, DOUT10, DIN2; amplifier on expander P0 |
| BOOT | GPIO28 |

Pin definitions follow [Waveshare's board support package](https://github.com/waveshareteam/ESP32-C5-Touch-LCD-1.69/tree/136f2a8c68b3808ce4a9dbea218e9c3a4928212f/example/esp-idf/components/esp32_c5_touch_lcd_1_69). The [hardware guide](https://docs.waveshare.com/ESP32-C5-Touch-LCD-1.69) describes the dedicated RTC backup battery connection and hardware power button.

## Build

`tools/build_c5_169.ps1 -Package` builds the application, filesystem and flasher package. It isolates this profile's Arduino3.3.12 / ESP-IDF5.5.5 and NimBLE2.5.1 from existing S3 builds. It requires the pinned RISC-V14.2.0+20260121 and esptool5.4.0 seed tools, or an existing populated private cache. Application and LittleFS output is under `.pio/build/waveshare_c5_169`.

Flash layout: bootloader at0x2000, partitions at0x8000, OTA selector at0xe000, application at0x10000, LittleFS at0xc10000. The 0x3f0000-byte filesystem image is required for a first installation. Preserve LittleFS and NVS during subsequent updates; they contain user data. Check chip identity, the 16 MB geometry, bootloader DIO header, application size, and the complete backup before writing. Other board packages must never be used on this board.

## Development checks

The build targets 16 MB flash and 4 MB PSRAM. The portrait UI uses 14 px body text and 18 px headings. The radar draws a rectangular grid and sweep across the native 240 Ã— 280 panel. Open Settings from Tools â†’ System. The list scrolls independently of the Home button. The default Dragon Ball palette uses a black field, charcoal controls, and an amber sweep.

Verified on the board: application and filesystem flash hashes; 23 startup self-tests; passive Wi-Fi/BLE reception; LittleFS availability to badges and BLE profiles; RTC write/readback; clock and timer operation with scanning paused; scan resumption on returning to the radar; injected pointer press/release through LVGL. These checks do not establish physical operation of every feature. Touch and display acceptance, audio, rotation, CSI, node interoperability, and the full radio workflow matrix still need completion before release.

## Watch faces and updates

Analog faces use the full panel without a second digital clock beneath them. Digital faces remain digital. The themed logos, Nyan animation and lockpick hands retain their original artwork. Swipe up from the lower half of the clock to return; swipe horizontally to change faces.

Use Update for an existing C5 1.69 installation to preserve settings, saved captures, themes and badges. A saved 240 × 240 badge remains visible, centered on the taller screen; new uploads use 240 × 280. The initial filesystem layout is unchanged.
