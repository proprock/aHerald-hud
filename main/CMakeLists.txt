
idf_component_register(
    SRCS
        "main.cpp"
        # Pure core, also built and tested on the host (test/host)
        "core/about.cpp"
        "core/agents.cpp"
        "core/charge.cpp"
        "core/clock.cpp"
        "core/crc32.cpp"
        "core/debug.cpp"
        "core/diag.cpp"
        "core/dashboard.cpp"
        "core/digits.cpp"
        "core/blocks.cpp"
        "core/burn.cpp"
        "core/buttons.cpp"
        "core/draw.cpp"
        "core/frame.cpp"
        "core/keyboard.cpp"
        "core/hud_state.cpp"
        "core/links.cpp"
        "core/mascot.cpp"
        "core/message.cpp"
        "core/networks.cpp"
        "core/nav.cpp"
        "core/orientation.cpp"
        "core/pace.cpp"
        "core/prefs.cpp"
        "core/probe.cpp"
        "core/refresh.cpp"
        "core/render.cpp"
        "core/shot.cpp"
        "core/sleep.cpp"
        "core/station.cpp"
        "core/show.cpp"
        "core/text.cpp"
        "core/watchdog.cpp"
        "core/weather.cpp"
        "core/touch.cpp"
        # Device glue
        "app/app_event.cpp"
        "app/awake.cpp"
        "app/battery.cpp"
        "app/debug_log.cpp"
        "app/display_loop.cpp"
        "app/deep_sleep.cpp"
        "app/cable.cpp"
        "app/core_dump.cpp"
        "app/firmware_info.cpp"
        "app/loop_watch.cpp"
        "app/model.cpp"
        "app/rtc.cpp"
        "app/screen.cpp"
        "app/sensor_bus.cpp"
        "app/settings.cpp"
        "app/touch_panel.cpp"
        "app/weather_link.cpp"
        "app/usb_link.cpp"
        "app/wifi_link.cpp"
        # From Seeed's OSHW-reTerminal-Sticky dashboard example (MIT, see NOTICE.md)
        "seeed/board.cpp"
        "seeed/canvas.cpp"
        "seeed/font.cpp"
        "seeed/sticky_buttons.cpp"
        "seeed/sticky_buzzer.cpp"
        "seeed/sticky_charger.cpp"
        "seeed/sticky_display.cpp"
        "seeed/sticky_imu.cpp"
        "seeed/sticky_sht40.cpp"
    INCLUDE_DIRS "." "core" "app" "seeed"
    REQUIRES
        app_update
        bootloader_support
        button
        driver
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_ledc
        esp_driver_spi
        esp_driver_uart
        esp_event
        esp_http_client
        esp_netif
        esp_pm
        esp_timer
        esp_wifi
        espcoredump
        gt911
        pcf8563
        json
        nvs_flash
        seeed_epaper
)
# The version with its commit and the commit's date (HUD-025), from git at every build into
# build_info.h, so a new commit or an edit shows without configuring again.
set(AHUD_BUILD_INFO "${CMAKE_CURRENT_BINARY_DIR}/build_info.h")
add_custom_target(ahud_build_info
    COMMAND ${CMAKE_COMMAND}
        "-DSOURCE_DIR=${CMAKE_CURRENT_LIST_DIR}"
        "-DVERSION_FILE=${CMAKE_CURRENT_LIST_DIR}/../version.txt"
        "-DOUTPUT=${AHUD_BUILD_INFO}"
        -P "${CMAKE_CURRENT_LIST_DIR}/build_info.cmake"
    BYPRODUCTS "${AHUD_BUILD_INFO}"
    VERBATIM)
add_dependencies(${COMPONENT_LIB} ahud_build_info)
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# `idf.py -DAHUD_MEASURE=ON build` logs the time of each draw's steps (HUD-008).
option(AHUD_MEASURE "Log draw timings" OFF)
if(AHUD_MEASURE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_MEASURE=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_MEASURE=0)
endif()
# `idf.py -DAHUD_POWER_PROBE=ON build` turns on battery through four variants (base, touch asleep,
# SD powered, accelerometer at 104 Hz), 4 minutes each, and logs each one's average current, and
# each change between active and still (HUD-043 steps 8 and 9).
# `idf.py -DAHUD_PANIC_TEST=ON build` panics a minute after boot (HUD-082), to check by hand that a
# debug build writes a core dump and logs it at the next start. Never for use: it panics every boot.
option(AHUD_PANIC_TEST "Panic a minute after boot to test the core dump" OFF)
if(AHUD_PANIC_TEST)
    if(DEFINED AHUD_DEBUG_LOG AND NOT AHUD_DEBUG_LOG)
        message(FATAL_ERROR "AHUD_PANIC_TEST needs AHUD_DEBUG_LOG=ON")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_PANIC_TEST=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_PANIC_TEST=0)
endif()
option(AHUD_POWER_PROBE "Measure the draw of touch, SD and accelerometer" OFF)
if(AHUD_POWER_PROBE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_POWER_PROBE=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_POWER_PROBE=0)
endif()
# The debug log (HUD-059): about 256 KB of PSRAM of events read over USB with aHerald's `--hud-log`,
# with the debug-only features built on it (HUD-064, HUD-065). On by default, so every build but an
# official release has it (owner, 2026-12-10, HUD-075); the `Release` workflow builds with
# `-DAHUD_DEBUG_LOG=OFF`, which compiles every event point out and leaves "log" out of the hello; the
# power log and the problem log in RTC memory stay.
option(AHUD_DEBUG_LOG "Keep the debug log in PSRAM" ON)
if(AHUD_DEBUG_LOG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_DEBUG_LOG=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_DEBUG_LOG=0)
endif()
# `idf.py -DAHUD_DEBUG_LOG=ON -DAHUD_IMU_TRACE=ON build` writes every sample the accelerometer's FIFO
# gives (12.5 Hz) into the debug log, with its time, for tuning the turn detection against walking
# (HUD-060). About 4.5 minutes fit.
option(AHUD_IMU_TRACE "Log every accelerometer reading into the debug log" OFF)
if(AHUD_IMU_TRACE AND NOT AHUD_DEBUG_LOG)
    message(FATAL_ERROR "AHUD_IMU_TRACE needs AHUD_DEBUG_LOG=ON")
endif()
if(AHUD_IMU_TRACE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_IMU_TRACE=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_IMU_TRACE=0)
endif()

# `idf.py -DAHUD_RTC_PATTERN=ON build` lays a pattern over the power log's place in RTC memory before
# deep sleep and reports after the wake which bytes changed (HUD-059). It wipes the power log at
# each sleep, so it is for that test only.
option(AHUD_RTC_PATTERN "Check RTC memory across deep sleep with a pattern" OFF)
if(AHUD_RTC_PATTERN)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_RTC_PATTERN=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_RTC_PATTERN=0)
endif()

# The mascot images (HUD-004): made at build time from their high-resolution sources.
set(AHUD_MASCOT_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/mascots_data.h")
file(GLOB AHUD_MASCOT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../assets/mascots/*.pgm")
add_custom_command(
    OUTPUT "${AHUD_MASCOT_HEADER}"
    COMMAND ${PYTHON} "${CMAKE_CURRENT_LIST_DIR}/../scripts/mascots.py"
            "${CMAKE_CURRENT_LIST_DIR}/../assets/mascots" "${AHUD_MASCOT_HEADER}"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../scripts/mascots.py" ${AHUD_MASCOT_SOURCES}
    COMMENT "Scaling the mascot images"
    VERBATIM)
add_custom_target(ahud_mascots DEPENDS "${AHUD_MASCOT_HEADER}")
add_dependencies(${COMPONENT_LIB} ahud_mascots)
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
