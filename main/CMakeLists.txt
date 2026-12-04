file(READ "${CMAKE_CURRENT_LIST_DIR}/../version.txt" AHUD_VERSION)
string(STRIP "${AHUD_VERSION}" AHUD_VERSION)

idf_component_register(
    SRCS
        "main.cpp"
        # Pure core, also built and tested on the host (test/host)
        "core/about.cpp"
        "core/clock.cpp"
        "core/crc32.cpp"
        "core/dashboard.cpp"
        "core/digits.cpp"
        "core/blocks.cpp"
        "core/draw.cpp"
        "core/frame.cpp"
        "core/hud_state.cpp"
        "core/links.cpp"
        "core/mascot.cpp"
        "core/message.cpp"
        "core/nav.cpp"
        "core/orientation.cpp"
        "core/prefs.cpp"
        "core/refresh.cpp"
        "core/render.cpp"
        "core/shot.cpp"
        "core/show.cpp"
        "core/text.cpp"
        "core/weather.cpp"
        "core/touch.cpp"
        # Device glue
        "app/app_event.cpp"
        "app/battery.cpp"
        "app/firmware_info.cpp"
        "app/model.cpp"
        "app/rtc.cpp"
        "app/screen.cpp"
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
        gt911
        pcf8563
        json
        nvs_flash
        seeed_epaper
)
target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_FIRMWARE_VERSION="${AHUD_VERSION}")
# The About page's date (HUD-023): the commit's, in UTC, which a reproducible build keeps, unlike the
# build's time; empty without git. A new commit or checkout configures again to pick it up.
execute_process(
    COMMAND ${CMAKE_COMMAND} -E env TZ=UTC git log -1 --format=%cd "--date=format-local:%Y-%m-%d %H:%M"
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE AHUD_COMMIT_DATE
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(NOT AHUD_COMMIT_DATE MATCHES "^[0-9-]+ [0-9:]+$")
    set(AHUD_COMMIT_DATE "")
endif()
execute_process(
    COMMAND git rev-parse --absolute-git-dir
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE AHUD_GIT_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(AHUD_GIT_DIR AND EXISTS "${AHUD_GIT_DIR}/logs/HEAD")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AHUD_GIT_DIR}/logs/HEAD")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_COMMIT_DATE="${AHUD_COMMIT_DATE}")
# `idf.py -DAHUD_MEASURE=ON build` logs the time of each draw's steps (HUD-008).
option(AHUD_MEASURE "Log draw timings" OFF)
if(AHUD_MEASURE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_MEASURE=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AHUD_MEASURE=0)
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
