cmake_minimum_required(VERSION 3.25)
project(PolyGlueKeys LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(keys-core STATIC keys.cpp)
set_target_properties(keys-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(keys-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(keys-core ../generated LANGUAGES cpp swift)
