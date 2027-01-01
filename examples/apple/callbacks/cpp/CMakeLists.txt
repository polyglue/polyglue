cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleCallbacks LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

add_library(callbacks-core STATIC downloader.cpp counter.cpp checker.cpp)
set_target_properties(callbacks-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(callbacks-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(callbacks-core ../generated LANGUAGES cpp swift)
