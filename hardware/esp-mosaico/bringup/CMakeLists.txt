cmake_minimum_required(VERSION 3.24)
get_filename_component(DRAGON_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS
    "${DRAGON_ROOT}/.work/esp-mosaico-bsp/components/esp-mosaico-bsp"
    "${DRAGON_ROOT}/.work/esp-mosaico-bsp/components/mosaico_nand_storage")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
set(PROJECT_VER "mosaico-bringup.1")
project(DragonDetectorMosaicoBringup)
