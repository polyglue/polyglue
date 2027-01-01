cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeRecordLists LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(record-lists-module STATIC)
target_compile_options(record-lists-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(record-lists-module generated LANGUAGES c)

add_executable(shapes-cpp shapes-cpp.cpp shapes-c.c)
set_target_properties(shapes-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(shapes-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(shapes-cpp PRIVATE record-lists-module)
add_test(NAME shapes-cpp COMMAND shapes-cpp)
