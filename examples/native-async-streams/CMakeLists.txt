cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeAsyncStreams LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ async streams consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(ticker-module STATIC)
target_compile_options(ticker-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(ticker-module generated LANGUAGES c)

add_executable(ticker-c ticker-c.c)
set_target_properties(ticker-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(ticker-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(ticker-c PRIVATE ticker-module)
add_test(NAME ticker-c COMMAND ticker-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(ticker-cpp ticker-cpp.cpp)
    set_target_properties(ticker-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(ticker-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(ticker-cpp PRIVATE ticker-module)
    add_test(NAME ticker-cpp COMMAND ticker-cpp)
endif()
