cmake_minimum_required(VERSION 3.25)
project(PolyGlueResultExample LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ result fixture" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(login-example STATIC)
polyglue_add_module(login-example generated LANGUAGES c)

add_executable(result-c result-c.c)
set_target_properties(result-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(result-c PRIVATE login-example)
add_test(NAME result-c COMMAND result-c)
set_tests_properties(result-c PROPERTIES TIMEOUT 10)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(result-cpp result-cpp.cpp login-provider.cpp)
    set_target_properties(result-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(result-cpp PRIVATE login-example)
    add_test(NAME result-cpp COMMAND result-cpp)
    set_tests_properties(result-cpp PROPERTIES TIMEOUT 10)
endif()
