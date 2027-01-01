cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleInheritance LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(zoo-core STATIC zoo.cpp)
set_target_properties(zoo-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(zoo-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(zoo-core ../generated LANGUAGES cpp swift)
