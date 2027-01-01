cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleAvailability LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(availability-core STATIC probe.cpp)
set_target_properties(availability-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(availability-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(availability-core ../generated LANGUAGES cpp swift)
