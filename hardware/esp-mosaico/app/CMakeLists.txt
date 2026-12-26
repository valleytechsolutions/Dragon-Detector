cmake_minimum_required(VERSION 3.24)
get_filename_component(DRAGON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(version_header "${DRAGON_ROOT}/firmware/include/dragon_version.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_header}")
file(STRINGS "${version_header}" version_line REGEX "^#define DRAGON_VERSION ")
if(NOT version_line MATCHES "^#define DRAGON_VERSION \"([0-9]+\\.[0-9]+\\.[0-9]+)\"$")
    message(FATAL_ERROR "Missing DRAGON_VERSION in ${version_header}")
endif()
set(PROJECT_VER "${CMAKE_MATCH_1}")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
set(EXTRA_COMPONENT_DIRS
    "${DRAGON_ROOT}/.work/arduino-esp32"
    "${DRAGON_ROOT}/.work/arduino-lib-builder/components/arduino_tinyusb"
    "${DRAGON_ROOT}/.work/esp-mosaico-bsp/components/esp-mosaico-bsp"
    "${DRAGON_ROOT}/.work/esp-mosaico-bsp/components/mosaico_nand_storage"
    "${CMAKE_CURRENT_LIST_DIR}/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
add_compile_definitions(BOARD_ESP_MOSAICO ARDUINO_ARCH_ESP32=1
    ARDUINO_USB_MODE=0 ARDUINO_USB_CDC_ON_BOOT=1 BOARD_HAS_PSRAM
    DRAGON_WIFI_CLOCK DRAGON_BADUSB=0 LV_CONF_INCLUDE_SIMPLE)
include_directories("${DRAGON_ROOT}/firmware/include")
project(DragonDetectorMosaico)

# IDF already hides its SDK and native project paths. Also cover the shared
# application and local components above this project directory.
idf_build_get_property(mosaico_components BUILD_COMPONENTS)
foreach(component IN LISTS mosaico_components)
    idf_component_get_property(component_dir ${component} COMPONENT_DIR)
    idf_component_get_property(component_lib ${component} COMPONENT_LIB)
    cmake_path(IS_PREFIX DRAGON_ROOT "${component_dir}" NORMALIZE in_repository)
    if(in_repository AND TARGET ${component_lib})
        get_target_property(component_type ${component_lib} TYPE)
        get_target_property(component_imported ${component_lib} IMPORTED)
        if(NOT component_imported AND NOT component_type STREQUAL "INTERFACE_LIBRARY")
            target_compile_options(${component_lib} PRIVATE
                "-fmacro-prefix-map=${DRAGON_ROOT}=."
                "-ffile-prefix-map=${DRAGON_ROOT}=."
                "-fmacro-prefix-map=/${DRAGON_ROOT}=."
                "-ffile-prefix-map=/${DRAGON_ROOT}=.")
        endif()
    endif()
endforeach()

# Local dependency directories can be junctions to an existing checkout. The
# compiler records the resolved source path, so cover that path as well.
foreach(dependency arduino-esp32 arduino-lib-builder esp-mosaico-bsp esp-nimble-cpp)
    file(REAL_PATH "${DRAGON_ROOT}/.work/${dependency}" dependency_dir)
    foreach(component IN LISTS mosaico_components)
        idf_component_get_property(component_dir ${component} COMPONENT_DIR)
        file(REAL_PATH "${component_dir}" resolved_component_dir)
        cmake_path(IS_PREFIX dependency_dir "${resolved_component_dir}" NORMALIZE from_dependency)
        if(from_dependency)
            idf_component_get_property(component_lib ${component} COMPONENT_LIB)
            if(TARGET ${component_lib})
                get_target_property(component_type ${component_lib} TYPE)
                get_target_property(component_imported ${component_lib} IMPORTED)
                if(NOT component_imported AND NOT component_type STREQUAL "INTERFACE_LIBRARY")
                    target_compile_options(${component_lib} PRIVATE
                        "-fmacro-prefix-map=${dependency_dir}=dependencies/${dependency}"
                        "-ffile-prefix-map=${dependency_dir}=dependencies/${dependency}"
                        "-fmacro-prefix-map=/${dependency_dir}=dependencies/${dependency}"
                        "-ffile-prefix-map=/${dependency_dir}=dependencies/${dependency}")
                endif()
            endif()
        endif()
    endforeach()
endforeach()

# Fresh installs initialize only the NOR file partition. NAND is separate and
# must never be formatted automatically after a failed mount.
set(littlefs_py_venv "${CMAKE_BINARY_DIR}/littlefs_py_venv")
set(littlefs_py_requirements "${CMAKE_CURRENT_LIST_DIR}/littlefs-requirements.txt")
littlefs_create_partition_image(spiffs "${DRAGON_ROOT}/firmware/data" FLASH_IN_PROJECT)

if(CONFIG_TINYUSB_ENABLED)
    # Arduino's CDC sources consume these headers as well as the USB stack.
    idf_component_get_property(tinyusb_library arduino_tinyusb COMPONENT_LIB)
    target_compile_definitions(${tinyusb_library} INTERFACE CFG_TUSB_MCU=OPT_MCU_ESP32S31)
endif()
