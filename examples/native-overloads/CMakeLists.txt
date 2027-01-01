cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeOverloads LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ overloads consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(overloads-module STATIC)
target_compile_options(overloads-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(overloads-module generated LANGUAGES c)

add_executable(directory-c directory-c.c)
set_target_properties(directory-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(directory-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(directory-c PRIVATE overloads-module)
add_test(NAME directory-c COMMAND directory-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(directory-cpp directory-cpp.cpp)
    set_target_properties(directory-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(directory-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(directory-cpp PRIVATE overloads-module)
    add_test(NAME directory-cpp COMMAND directory-cpp)
endif()
