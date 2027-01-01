cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftArrays LANGUAGES C CXX)

include(../../native-arrays/generated/support/cmake/polyglue.cmake)

add_library(swift-arrays-fixture STATIC ../../native-arrays/array-provider.cpp ../../native-arrays/apple/arrays-fixture.cpp)
polyglue_add_module(swift-arrays-fixture ../../native-arrays/generated LANGUAGES cpp swift)
target_compile_options(swift-arrays-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-arrays-fixture PROPERTIES CXX_EXTENSIONS OFF)
