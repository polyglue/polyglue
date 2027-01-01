cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeRecursiveRecords LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ recursive records consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(recursive-records-module STATIC)
target_compile_options(recursive-records-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(recursive-records-module generated LANGUAGES c)

add_executable(garden-c garden-c.c)
set_target_properties(garden-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(garden-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(garden-c PRIVATE recursive-records-module)
add_test(NAME garden-c COMMAND garden-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(garden-cpp garden-cpp.cpp)
    set_target_properties(garden-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(garden-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(garden-cpp PRIVATE recursive-records-module)
    add_test(NAME garden-cpp COMMAND garden-cpp)
endif()
