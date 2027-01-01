cmake_minimum_required(VERSION 3.25)
project(PolyGlueListExample LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ list example" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(lists-module STATIC)
polyglue_add_module(lists-module generated LANGUAGES c)

add_library(list-fixture STATIC list-fixture.c)
set_target_properties(list-fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(list-fixture PUBLIC lists-module)

add_executable(list-c list-c.c)
set_target_properties(list-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(list-c PRIVATE list-fixture)
add_test(NAME list-c COMMAND list-c)
set_tests_properties(list-c PROPERTIES TIMEOUT 10)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(list-cpp list-cpp.cpp list-handover.c)
    set_target_properties(list-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(list-cpp PRIVATE list-fixture)
    add_test(NAME list-cpp COMMAND list-cpp)
    set_tests_properties(list-cpp PROPERTIES TIMEOUT 10)
endif()
