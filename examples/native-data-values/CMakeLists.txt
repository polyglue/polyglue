cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeDataValues LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ data values consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(archive-module STATIC)
target_compile_options(archive-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(archive-module generated LANGUAGES c)

add_executable(archive-c archive-c.c)
set_target_properties(archive-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(archive-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(archive-c PRIVATE archive-module)
add_test(NAME archive-c COMMAND archive-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(archive-cpp archive-cpp.cpp)
    set_target_properties(archive-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(archive-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(archive-cpp PRIVATE archive-module)
    add_test(NAME archive-cpp COMMAND archive-cpp)
endif()
