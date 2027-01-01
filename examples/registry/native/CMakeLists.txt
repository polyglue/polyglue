cmake_minimum_required(VERSION 3.25)
project(PolyGlueServices LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The Apple checks reach the C++ core through the static operations of apple.yaml.
add_library(services-native STATIC services-core.cpp ../apple/services-core.cpp)
set_target_properties(services-native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(services-native PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(services-native PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(services-native ../generated LANGUAGES cpp swift)
