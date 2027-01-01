cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeStreams LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)
find_package(Threads REQUIRED)

add_library(readings-example STATIC)
polyglue_add_module(readings-example generated LANGUAGES c)

add_executable(readings-cpp readings-cpp.cpp readings-c.c)
set_target_properties(readings-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(readings-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(readings-cpp PRIVATE readings-example Threads::Threads)
add_test(NAME readings-cpp COMMAND readings-cpp)
