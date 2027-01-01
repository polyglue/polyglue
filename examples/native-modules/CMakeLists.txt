cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeModules LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ module consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(modules-module STATIC)
polyglue_add_module(modules-module domain/generated LANGUAGES c)
polyglue_add_module(modules-module repository/generated LANGUAGES c)

add_executable(modules-c modules-c.c)
set_target_properties(modules-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(modules-c PRIVATE modules-module)
add_test(NAME modules-c COMMAND modules-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(modules-cpp modules-cpp.cpp)
    set_target_properties(modules-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(modules-cpp PRIVATE modules-module)
    add_test(NAME modules-cpp COMMAND modules-cpp)
endif()
