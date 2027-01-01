cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcAvailability LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(../generated/support/cmake/polyglue.cmake)

add_library(availability-core STATIC ../cpp/probe.cpp)
target_compile_options(availability-core PRIVATE -Wall -Wextra -Werror -Wunguarded-availability-new)
polyglue_add_module(availability-core ../generated LANGUAGES cpp objc)
set_target_properties(availability-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(availability-objc-check availability-check.m objc-camera.m)
target_compile_options(availability-objc-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -Wunguarded-availability-new)
target_link_libraries(availability-objc-check PRIVATE availability-core)
add_test(NAME availability-objc-check COMMAND availability-objc-check)
