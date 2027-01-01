cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeInheritance LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ inheritance consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(inheritance-module STATIC)
target_compile_options(inheritance-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(inheritance-module generated LANGUAGES c)

add_executable(zoo-c zoo-c.c)
set_target_properties(zoo-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(zoo-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(zoo-c PRIVATE inheritance-module)
add_test(NAME zoo-c COMMAND zoo-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(zoo-cpp zoo-cpp.cpp)
    set_target_properties(zoo-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(zoo-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(zoo-cpp PRIVATE inheritance-module)
    add_test(NAME zoo-cpp COMMAND zoo-cpp)
endif()
