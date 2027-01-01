cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleNothrow LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(labels-core STATIC labels.cpp)
set_target_properties(labels-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(labels-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(labels-core ../generated LANGUAGES cpp swift)
