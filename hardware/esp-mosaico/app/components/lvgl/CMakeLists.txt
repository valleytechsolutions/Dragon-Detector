file(GLOB_RECURSE lvgl_sources "${DRAGON_ROOT}/hardware/spotpear/lib/lvgl/src/*.c")
idf_component_register(SRCS ${lvgl_sources}
    INCLUDE_DIRS "${DRAGON_ROOT}/hardware/spotpear/lib/lvgl"
    REQUIRES arduino-esp32)
