cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeKeyed LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ sets and maps consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(keyed-module STATIC)
target_compile_options(keyed-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(keyed-module generated LANGUAGES c)

add_executable(inventory-c inventory-c.c)
set_target_properties(inventory-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(inventory-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(inventory-c PRIVATE keyed-module)
add_test(NAME inventory-c COMMAND inventory-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(inventory-cpp inventory-cpp.cpp)
    set_target_properties(inventory-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(inventory-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(inventory-cpp PRIVATE keyed-module)
    add_test(NAME inventory-cpp COMMAND inventory-cpp)
endif()
