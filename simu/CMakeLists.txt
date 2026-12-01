cmake_minimum_required(VERSION 3.21)
project(m5gfx_cpp_simulator VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)

get_filename_component(MOONCAKE_UI_DIR "${CMAKE_CURRENT_LIST_DIR}/../components/mooncake-ui" ABSOLUTE)
set(MCUI_RENDER_VECTOR ON)
add_subdirectory("${MOONCAKE_UI_DIR}" mooncake-ui)

# sdl
find_package(SDL2 REQUIRED SDL2)
include_directories(PUBLIC ${SDL2_INCLUDE_DIRS})

# M5GFX sources
set(M5GFX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dependencies/M5GFX")
file(GLOB M5GFX_SOURCES
    "${M5GFX_DIR}/src/*.cpp"
    "${M5GFX_DIR}/src/lgfx/v1/*.cpp"
    "${M5GFX_DIR}/src/lgfx/v1/misc/*.cpp"
    "${M5GFX_DIR}/src/lgfx/v1/panel/*.cpp"
    "${M5GFX_DIR}/src/lgfx/v1/touch/*.cpp"
    "${M5GFX_DIR}/src/lgfx/utility/*.c"
    "${M5GFX_DIR}/src/lgfx/Fonts/efont/*.c"
    "${M5GFX_DIR}/src/lgfx/Fonts/IPA/*.c"
    "${M5GFX_DIR}/src/lgfx/v1/platforms/sdl/*.cpp"
)
add_library(M5GFX STATIC ${M5GFX_SOURCES})
target_include_directories(M5GFX PUBLIC 
    "${M5GFX_DIR}/src"
    "${SDL2_INCLUDE_DIRS}"
)
target_link_libraries(M5GFX PUBLIC ${SDL2_LIBRARIES})

# Mooncake 
set(MOONCAKE_BUILD_EXAMPLE OFF)
add_subdirectory(dependencies/mooncake)

# Mooncake log
set(MOONCAKE_LOG_BUILD_EXAMPLE OFF)
add_subdirectory(dependencies/mooncake_log)

# Arduinojson
add_subdirectory(dependencies/ArduinoJson)

# App layer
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

add_executable(m5gfx_cpp_simulator utils/sdl_main.cpp main.cpp ${MY_SRCS})
set(imu_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_imu")
set(fft_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_fft")
set(badge_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_badge")
set(alarm_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_alarm_clock")
set(setup_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_setup")
set(watch_face_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_watch_face")
set(lucky_wheel_app_dir "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_lucky_wheel")
target_sources(m5gfx_cpp_simulator PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_stopwatch/model/stopwatch.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_stopwatch/view/view.cpp"
    "${imu_app_dir}/app_imu.cpp"
    "${imu_app_dir}/view/view.cpp"
    "${fft_app_dir}/app_fft.cpp"
    "${fft_app_dir}/view/view.cpp"
    "${badge_app_dir}/app_badge.cpp"
    "${badge_app_dir}/view/badge.cpp"
    "${alarm_app_dir}/app_alarm_clock.cpp"
    "${alarm_app_dir}/model/alarm_clock.cpp"
    "${alarm_app_dir}/view/add_alarm.cpp"
    "${alarm_app_dir}/view/alarm_list.cpp"
    "${alarm_app_dir}/view/trigger_alarm.cpp"
    "${setup_app_dir}/app_setup.cpp"
    "${setup_app_dir}/view/view.cpp"
    "${setup_app_dir}/view/about.cpp"
    "${setup_app_dir}/view/datetime.cpp"
    "${setup_app_dir}/view/touch_grid.cpp"
    "${lucky_wheel_app_dir}/app_lucky_wheel.cpp"
    "${lucky_wheel_app_dir}/view/selection.cpp"
    "${lucky_wheel_app_dir}/view/wheel.cpp"
    "${watch_face_app_dir}/app_watch_face.cpp"
    "${watch_face_app_dir}/view/watch_face_manager.cpp"
    "${watch_face_app_dir}/view/classic.cpp"
    "${watch_face_app_dir}/view/number_flow.cpp"
    "${watch_face_app_dir}/view/big_number.cpp"
    "${watch_face_app_dir}/view/simple.cpp"
    "${watch_face_app_dir}/view/meridian.cpp")
find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
stopwatch_bake_assets(m5gfx_cpp_simulator "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main")
set_target_properties(m5gfx_cpp_simulator PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS ON
)

target_include_directories(m5gfx_cpp_simulator PUBLIC ${MY_INCS})
target_include_directories(m5gfx_cpp_simulator PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/common/arc_top_clock"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/common/status_bar"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_launcher/view"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/apps/app_stopwatch/view"
    "${imu_app_dir}"
    "${fft_app_dir}"
    "${badge_app_dir}"
    "${alarm_app_dir}"
    "${setup_app_dir}"
    "${watch_face_app_dir}"
    "${lucky_wheel_app_dir}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/hal"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/hal/boot_logo"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main/hal/display_probe"
    "${MOONCAKE_UI_DIR}/backends/m5gfx"
    "${CMAKE_CURRENT_SOURCE_DIR}/../main"
)
target_link_libraries(m5gfx_cpp_simulator PRIVATE mcui::kit)

option(STOPWATCH_LAUNCHER_PROFILE "Replay and measure Launcher animations on startup" OFF)
if(STOPWATCH_LAUNCHER_PROFILE)
    target_compile_definitions(m5gfx_cpp_simulator PRIVATE STOPWATCH_LAUNCHER_PROFILE=1)
endif()

target_link_libraries(m5gfx_cpp_simulator PUBLIC 
    M5GFX
    ${SDL2_LIBRARIES}
    mooncake
    mooncake_log
    ArduinoJson
    pthread
)
