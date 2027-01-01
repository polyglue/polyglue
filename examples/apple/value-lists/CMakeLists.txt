cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftValueLists LANGUAGES C CXX)

include(../../native-lists/generated/support/cmake/polyglue.cmake)

add_library(swift-value-lists-fixture STATIC list-provider.cpp)
polyglue_add_module(swift-value-lists-fixture ../../native-lists/generated LANGUAGES cpp swift)
target_compile_options(swift-value-lists-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-value-lists-fixture PROPERTIES CXX_EXTENSIONS OFF)
