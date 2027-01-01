cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleGenerics LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(catalog-core STATIC catalog.cpp)
set_target_properties(catalog-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(catalog-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(catalog-core ../generated LANGUAGES cpp swift)
