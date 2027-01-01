cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeNested LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(nested-module STATIC)
target_compile_options(nested-module PRIVATE -Wall -Wextra -Wpedantic -Werror)
polyglue_add_module(nested-module generated LANGUAGES cpp)

add_executable(scores-cpp scores-cpp.cpp)
set_target_properties(scores-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(scores-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(scores-cpp PRIVATE nested-module)
add_test(NAME scores-cpp COMMAND scores-cpp)
