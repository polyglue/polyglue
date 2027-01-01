cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeRegistry LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(registry-example STATIC)
polyglue_add_module(registry-example generated LANGUAGES c)

add_executable(registry-c registry-c.c)
add_executable(registry-cpp registry-cpp.cpp)

foreach(program registry-c registry-cpp)
    set_target_properties(${program} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(${program} PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(${program} PRIVATE registry-example)
    add_test(NAME ${program} COMMAND ${program})
endforeach()
