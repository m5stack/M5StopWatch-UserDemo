include("${CMAKE_CURRENT_LIST_DIR}/../tools/asset_baker/assets.cmake")
file(GLOB_RECURSE MY_SRCS
    "apps/*.c"
    "apps/*.cc"
    "apps/*.cpp"
    "hal/*.c"
    "hal/*.cc"
    "hal/*.cpp"
)

set(MY_INCS
    "."
)

idf_component_register(
    SRCS 
        "main.cpp"
        ${MY_SRCS}
    INCLUDE_DIRS 
        ${MY_INCS}
    EMBED_FILES
        "assets/sfx/boot_sfx.bin"
    EMBED_TXTFILES
        "hal/utils/config_ap/assets/badge_config_ap.html"
)

idf_build_get_property(asset_python PYTHON)
stopwatch_bake_assets(${COMPONENT_LIB} "${asset_python}" "${CMAKE_CURRENT_LIST_DIR}" --rgb565-swapped)
idf_build_get_property(firmware_version PROJECT_VER)
target_compile_definitions(${COMPONENT_LIB} PRIVATE STOPWATCH_FIRMWARE_VERSION="${firmware_version}")
target_include_directories(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/apps/common/arc_top_clock"
    "${CMAKE_CURRENT_LIST_DIR}/apps/common/status_bar")

if(CONFIG_STOPWATCH_LAUNCHER_PROFILE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE STOPWATCH_LAUNCHER_PROFILE=1)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/hal/display_probe")
endif()

set(STOPWATCH_LAUNCHER_STRIP_ROWS 16 CACHE STRING "Launcher RGB565 strip height")
set_source_files_properties("apps/app_launcher/view/view.cpp" PROPERTIES
    COMPILE_DEFINITIONS "STOPWATCH_LAUNCHER_STRIP_ROWS=${STOPWATCH_LAUNCHER_STRIP_ROWS}")

target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20>
)
