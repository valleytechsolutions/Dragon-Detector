# Mosaico browser transport

`bundle.js` is an unmodified browser bundle built from Espressif's
[esptool-js commit c3610b39e539bb04c69c824d9fe763ae50a0add7](https://github.com/espressif/esptool-js/tree/c3610b39e539bb04c69c824d9fe763ae50a0add7).
Run `npm ci` in that checkout to reproduce its upstream build. It pins
`esp-flasher-stub` 1.5.0 through the upstream lockfile. No local chip protocol
or stub changes are included. The transport is used only by the Mosaico
installer. Existing board installers retain their existing transport.

SHA-256 of the distributed bundle:

`76d0b5f05b17e14de096b0efe761ef315a069d39b1ab2bf958aa5a8a90a386c2`

The pinned commit contains ESP32-S31 support and upstream changes for USB OTG
reset and flash-read digest handling. Runtime dependency licenses for esptool-js,
esp-flasher-stub, pako and atob-lite accompany the bundle. The upstream test
suite and local installer tests exercise software behavior. Physical Mosaico
browser flashing remains unverified.

The hardware revision check uses a read-only eFuse register. Espressif's
[Mosaico BSP](https://github.com/esp-mosaico/esp-mosaico-bsp/blob/72705d960806c6c0890d465ce2e617ac9ea5beba/components/esp-mosaico-bsp/onboard/esp_mosaico.c)
reads the first 16 bits of `ESP_EFUSE_USER_DATA` as `(major << 8) | minor`.
The pinned ESP-IDF [field table](https://github.com/espressif/esp-idf/blob/528030656a8b10decb096b811a1bdd5ddc1eb4dd/components/efuse/esp32s31/esp_efuse_table.csv)
puts that field at block 3 bit 0. Its [register definition](https://github.com/espressif/esp-idf/blob/528030656a8b10decb096b811a1bdd5ddc1eb4dd/components/soc/esp32s31/register/soc/efuse_reg.h)
places `EFUSE_RD_USR_DATA0_REG` at the S31 eFuse base plus `0x88`.
The installer accepts only hardware revision `0x0102` and never writes eFuse.
