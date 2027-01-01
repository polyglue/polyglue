cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeResultParameters LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ result parameters consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(outcomes-example STATIC)
polyglue_add_module(outcomes-example generated LANGUAGES c)

add_executable(outcomes-c outcomes-c.c)
set_target_properties(outcomes-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(outcomes-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(outcomes-c PRIVATE outcomes-example)
add_test(NAME outcomes-c COMMAND outcomes-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(outcomes-cpp outcomes-cpp.cpp)
    set_target_properties(outcomes-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(outcomes-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(outcomes-cpp PRIVATE outcomes-example)
    add_test(NAME outcomes-cpp COMMAND outcomes-cpp)
endif()
