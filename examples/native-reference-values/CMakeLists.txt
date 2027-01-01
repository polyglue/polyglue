cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeReferenceValues LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ reference values consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(registry-example STATIC)
polyglue_add_module(registry-example generated LANGUAGES c)

add_executable(registry-c registry-c.c)
set_target_properties(registry-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(registry-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(registry-c PRIVATE registry-example)
add_test(NAME registry-c COMMAND registry-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(registry-cpp registry-cpp.cpp)
    set_target_properties(registry-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(registry-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(registry-cpp PRIVATE registry-example)
    add_test(NAME registry-cpp COMMAND registry-cpp)
endif()
