cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeValueConstants LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ constants consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(settings-example STATIC)
polyglue_add_module(settings-example generated LANGUAGES c)

add_executable(settings-c settings-c.c)
set_target_properties(settings-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(settings-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(settings-c PRIVATE settings-example)
add_test(NAME settings-c COMMAND settings-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(settings-cpp settings-cpp.cpp)
    set_target_properties(settings-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(settings-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(settings-cpp PRIVATE settings-example)
    add_test(NAME settings-cpp COMMAND settings-cpp)
endif()
