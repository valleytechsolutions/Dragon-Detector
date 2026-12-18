set(LVGL_ROOT "${DRAGON_ROOT}/hardware/spotpear/lib/lvgl")
file(GLOB_RECURSE lvgl_sources "${LVGL_ROOT}/src/*.c")
idf_component_register(
    SRCS "bringup.cpp" "${DRAGON_ROOT}/firmware/src/node_logo.cpp" ${lvgl_sources}
    INCLUDE_DIRS "." "${DRAGON_ROOT}/firmware/include" "${LVGL_ROOT}"
    PRIV_REQUIRES esp-mosaico-bsp espressif__esp_lcd_touch mosaico_nand_storage
        esp_wifi esp_event esp_netif nvs_flash esp_timer esp_psram)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    BOARD_ESP_MOSAICO DRAGON_NATIVE_LVGL LV_CONF_INCLUDE_SIMPLE)
target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=deprecated-enum-enum-conversion>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-error=misleading-indentation>)
