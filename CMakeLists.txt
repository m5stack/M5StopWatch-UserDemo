cmake_minimum_required(VERSION 3.21)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(StopWatch-UserDemo)

option(STOPWATCH_MCUI_OPTIMIZE "Compile the MooncakeUI component with -O2" ON)
if(STOPWATCH_MCUI_OPTIMIZE)
    idf_component_get_property(mcui_component mooncake-ui COMPONENT_LIB)
    target_compile_options(${mcui_component} PRIVATE -O2)
endif()
