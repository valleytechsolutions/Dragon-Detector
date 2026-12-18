# The upstream wrapper is used with the SDK's S31 NimBLE host.
file(GLOB nimble_sources "${DRAGON_ROOT}/.work/esp-nimble-cpp/src/*.cpp")
idf_component_register(SRCS ${nimble_sources}
    INCLUDE_DIRS "${DRAGON_ROOT}/.work/esp-nimble-cpp/src"
    REQUIRES bt nvs_flash arduino-esp32)
