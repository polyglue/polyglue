cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleCancellation LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(downloads-core STATIC downloads.cpp)
set_target_properties(downloads-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(downloads-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(downloads-core ../generated LANGUAGES cpp swift)
