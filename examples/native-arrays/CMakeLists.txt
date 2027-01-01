cmake_minimum_required(VERSION 3.25)
project(PolyGlueArrayExample LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ array example" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(array-fixture STATIC array-fixture.c)
set_target_properties(array-fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
polyglue_add_module(array-fixture generated LANGUAGES c)

add_executable(array-c array-c.c)
set_target_properties(array-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(array-c PRIVATE array-fixture)
add_test(NAME array-c COMMAND array-c)
set_tests_properties(array-c PROPERTIES TIMEOUT 10)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(array-cpp array-interop.c array-provider.cpp)
    set_target_properties(array-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(array-cpp PRIVATE array-fixture)
    add_test(NAME array-cpp COMMAND array-cpp)
    set_tests_properties(array-cpp PROPERTIES TIMEOUT 10)
endif()
