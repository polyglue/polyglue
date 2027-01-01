cmake_minimum_required(VERSION 3.25)
project(PolyGlueTimeline LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(timeline-core STATIC timeline.cpp)
set_target_properties(timeline-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(timeline-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(timeline-core ../generated LANGUAGES cpp swift)
