cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeCallbacks LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
include(generated/support/cmake/polyglue.cmake)

add_library(transfers-module STATIC)
target_compile_options(transfers-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(transfers-module generated LANGUAGES c)

add_executable(progress-cpp progress-cpp.cpp progress-c.c)
add_executable(review-cpp review-cpp.cpp review-c.c)

foreach(program progress-cpp review-cpp)
    set_target_properties(${program} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(${program} PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(${program} PRIVATE transfers-module Threads::Threads)
    add_test(NAME ${program} COMMAND ${program})
endforeach()
