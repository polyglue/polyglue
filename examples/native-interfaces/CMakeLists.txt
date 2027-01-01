cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeInterfaces LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(interfaces-module STATIC)
target_compile_options(interfaces-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(interfaces-module generated LANGUAGES c)

add_executable(greetings-cpp greetings-cpp.cpp greetings-c.c)
set_target_properties(greetings-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
set_target_properties(greetings-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(greetings-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(greetings-cpp PRIVATE interfaces-module)
add_test(NAME greetings-cpp COMMAND greetings-cpp)
