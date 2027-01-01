cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeConstants LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ constants consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(quotas-module STATIC)
target_compile_options(quotas-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(quotas-module generated LANGUAGES c)

add_executable(limits-c limits-c.c)
set_target_properties(limits-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(limits-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(limits-c PRIVATE quotas-module)
add_test(NAME limits-c COMMAND limits-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(limits-cpp limits-cpp.cpp)
    set_target_properties(limits-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(limits-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(limits-cpp PRIVATE quotas-module)
    add_test(NAME limits-cpp COMMAND limits-cpp)
endif()
