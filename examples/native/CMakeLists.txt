cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeExample LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ consumer/provider fixture" OFF)
set(POLYGLUE_CORE_MODE "embedded" CACHE STRING "Core mode of the programs, embedded or shared")
include(generated/support/cmake/polyglue.cmake)

add_library(calculator-fixture STATIC calculator-fixture.c)
set_target_properties(calculator-fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF POLYGLUE_CORE_MODE "${POLYGLUE_CORE_MODE}")
polyglue_add_module(calculator-fixture generated LANGUAGES c)

add_executable(calculator-c calculator-c.c)
set_target_properties(calculator-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(calculator-c PRIVATE calculator-fixture)
add_test(NAME calculator-c COMMAND calculator-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(calculator-cpp calculator-cpp.cpp calculator-handover.c)
    set_target_properties(calculator-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POLYGLUE_CORE_MODE "${POLYGLUE_CORE_MODE}")
    target_link_libraries(calculator-cpp PRIVATE calculator-fixture)
    add_test(NAME calculator-cpp COMMAND calculator-cpp)
endif()
