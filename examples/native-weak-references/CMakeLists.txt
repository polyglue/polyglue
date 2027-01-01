cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeWeakReferences LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(doorbell-example STATIC)
polyglue_add_module(doorbell-example generated LANGUAGES cpp)

add_executable(doorbell-cpp doorbell-cpp.cpp)
set_target_properties(doorbell-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(doorbell-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(doorbell-cpp PRIVATE doorbell-example)
add_test(NAME doorbell-cpp COMMAND doorbell-cpp)
