cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleStreams LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(telemetry-core STATIC telemetry.cpp)
set_target_properties(telemetry-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(telemetry-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(telemetry-core ../generated LANGUAGES cpp swift)
