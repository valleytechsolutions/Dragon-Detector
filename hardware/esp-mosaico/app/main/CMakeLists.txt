# Keep this list explicit so adding a module for another board cannot enable it here.
set(app_sources
    ascii_fonts.c audio.cpp audio_esp_mosaico.cpp background_radio.cpp
    badge.cpp badge_stock.cpp badusb.cpp badusb_mode.cpp ble_lab.cpp
    board_esp_mosaico.cpp csi_monitor.cpp detector.cpp logo.cpp main.cpp
    missions.cpp mosaico_storage.cpp network_tools.cpp node_logo.cpp node_mode.cpp
    node_ui.cpp notebook.cpp personal_theme.cpp personal_theme_draw.cpp portal.cpp
    radar_logo.cpp radio.cpp recipes.cpp recon.cpp recon_ui.cpp rotary_ui.cpp
    sd_maintenance.cpp sd_records.cpp sd_resources.cpp selftest.cpp storage.cpp
    ui.cpp ui_theme.cpp usb_drive.cpp vendor_registry.cpp vlad_art.cpp voice_recorder.cpp
    wardrive.cpp wardrive_upload.cpp watch_digits.c wearable.cpp)
list(TRANSFORM app_sources PREPEND "${DRAGON_ROOT}/firmware/src/")
list(APPEND app_sources "${DRAGON_ROOT}/lib/opendroneid/src/opendroneid.c")
idf_component_register(SRCS ${app_sources}
    INCLUDE_DIRS "${DRAGON_ROOT}/firmware/include" "${DRAGON_ROOT}/lib/opendroneid/src"
    REQUIRES arduino-esp32 lvgl esp-nimble-cpp esp-mosaico-bsp mosaico_nand_storage
    chmorgan__esp-libhelix-mp3 esp_wifi esp_event esp_netif esp_timer esp_pm
    esp_driver_uart esp_driver_gpio esp_driver_spi esp_lcd nvs_flash app_update
    esp_adc mbedtls fatfs bt espressif__esp_lcd_touch esp_http_server)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ODID_DISABLE_PRINTF)
