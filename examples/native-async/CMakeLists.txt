cmake_minimum_required(VERSION 3.25)
project(PolyGlueAsyncExample LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ async fixture" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(async-example STATIC)
polyglue_add_module(async-example generated LANGUAGES c)

set(programs sensor-c switch-c availability-c messages-c)

foreach(program IN LISTS programs)
    add_executable(${program} ${program}.c)
endforeach()

if(POLYGLUE_CPP_SAMPLE)
    find_package(Threads REQUIRED)
    set(samples coroutine-cpp cancel-cpp sensor-cpp switch-cpp availability-cpp messages-cpp)

    foreach(sample IN LISTS samples)
        add_executable(${sample} ${sample}.cpp)
        target_link_libraries(${sample} PRIVATE Threads::Threads)
    endforeach()

    target_sources(sensor-cpp PRIVATE sensor-inline.c)
    list(APPEND programs ${samples})
endif()

foreach(program IN LISTS programs)
    set_target_properties(${program} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(${program} PRIVATE async-example)
    add_test(NAME ${program} COMMAND ${program})
    set_tests_properties(${program} PROPERTIES TIMEOUT 30)
endforeach()
