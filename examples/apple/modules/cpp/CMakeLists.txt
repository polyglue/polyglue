cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleModules LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(modules-core STATIC users.cpp)
set_target_properties(modules-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(modules-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(modules-core ../domain/generated LANGUAGES cpp swift)
polyglue_add_module(modules-core ../repository/generated LANGUAGES cpp swift)
