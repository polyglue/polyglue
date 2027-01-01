cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeBuffers LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(imaging-module STATIC)
target_compile_options(imaging-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(imaging-module generated LANGUAGES cpp)

add_executable(frames-cpp frames-cpp.cpp)
set_target_properties(frames-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(frames-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(frames-cpp PRIVATE imaging-module)
add_test(NAME frames-cpp COMMAND frames-cpp)
