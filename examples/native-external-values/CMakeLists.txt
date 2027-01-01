cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeExternalValues LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
include(generated/support/cmake/polyglue.cmake)

add_library(tour-module STATIC)
target_include_directories(tour-module PUBLIC include)
polyglue_add_module(tour-module generated LANGUAGES c)

add_executable(tour-check tour-check.cpp tour-caller.c)
set_target_properties(tour-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(tour-check PRIVATE tour-module Threads::Threads)
add_test(NAME tour-check COMMAND tour-check)

foreach(target tour-module tour-check)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    endif()
endforeach()
