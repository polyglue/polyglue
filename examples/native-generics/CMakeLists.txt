cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeGenerics LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ generics consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(generics-module STATIC)
target_compile_options(generics-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(generics-module generated LANGUAGES c)

add_executable(pages-c pages-c.c)
set_target_properties(pages-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(pages-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(pages-c PRIVATE generics-module)
add_test(NAME pages-c COMMAND pages-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(pages-cpp pages-cpp.cpp)
    set_target_properties(pages-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(pages-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(pages-cpp PRIVATE generics-module)
    add_test(NAME pages-cpp COMMAND pages-cpp)
endif()
