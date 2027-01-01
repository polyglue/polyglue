cmake_minimum_required(VERSION 3.25)
project(PolyGlueNominalLists LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ example" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(nominal-lists-module STATIC)
polyglue_add_module(nominal-lists-module generated LANGUAGES c)

add_library(choices-fixture STATIC choices-fixture.c)
set_target_properties(choices-fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(choices-fixture PUBLIC nominal-lists-module)

add_executable(choices-c choices-c.c)
set_target_properties(choices-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(choices-c PRIVATE choices-fixture)
add_test(NAME choices-c COMMAND choices-c)
set_tests_properties(choices-c PROPERTIES TIMEOUT 10)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(choices-cpp choices-cpp.cpp choices-handover.c)
    set_target_properties(choices-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(choices-cpp PRIVATE choices-fixture)
    add_test(NAME choices-cpp COMMAND choices-cpp)
    set_tests_properties(choices-cpp PROPERTIES TIMEOUT 10)
endif()
