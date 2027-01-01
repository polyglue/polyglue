cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeAsyncReferences LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ async references consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(agents-module STATIC)
target_compile_options(agents-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(agents-module generated LANGUAGES c)

add_executable(agents-c agents-c.c)
set_target_properties(agents-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(agents-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(agents-c PRIVATE agents-module)
add_test(NAME agents-c COMMAND agents-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(agents-cpp agents-cpp.cpp)
    set_target_properties(agents-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(agents-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(agents-cpp PRIVATE agents-module)
    add_test(NAME agents-cpp COMMAND agents-cpp)
endif()
