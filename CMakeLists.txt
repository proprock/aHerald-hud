cmake_minimum_required(VERSION 3.16)
# Every build but an official release is a debug build (HUD-075); a debug build also writes a core
# dump to flash on a panic (HUD-082), which is an sdkconfig option, so it comes from a second
# defaults file. The release builds with -DAHUD_DEBUG_LOG=OFF and leaves it out. Defaults apply to a
# fresh sdkconfig only.
if(NOT DEFINED SDKCONFIG_DEFAULTS AND (NOT DEFINED AHUD_DEBUG_LOG OR AHUD_DEBUG_LOG))
    set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;sdkconfig.debug.defaults")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(aherald_hud)
