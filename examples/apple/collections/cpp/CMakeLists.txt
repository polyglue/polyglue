cmake_minimum_required(VERSION 3.25)
project(PolyGlueCollections LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(collections-core STATIC collections.cpp)
set_target_properties(collections-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(collections-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(collections-core ../generated LANGUAGES cpp swift)
