cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeStreamValues LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(feed-example STATIC)
polyglue_add_module(feed-example generated LANGUAGES cpp)

add_executable(feed-cpp feed-cpp.cpp)
set_target_properties(feed-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(feed-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(feed-cpp PRIVATE feed-example)
add_test(NAME feed-cpp COMMAND feed-cpp)
