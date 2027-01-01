cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeNames LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ names consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(names-module STATIC)
target_compile_options(names-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(names-module generated LANGUAGES c)

add_executable(accounts-c accounts-c.c)
set_target_properties(accounts-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(accounts-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(accounts-c PRIVATE names-module)
add_test(NAME accounts-c COMMAND accounts-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(accounts-cpp accounts-cpp.cpp)
    set_target_properties(accounts-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(accounts-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(accounts-cpp PRIVATE names-module)
    add_test(NAME accounts-cpp COMMAND accounts-cpp)
endif()
