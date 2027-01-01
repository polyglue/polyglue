cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftAsync LANGUAGES C CXX)

include(../../native-async/generated/support/cmake/polyglue.cmake)

add_library(swift-async-fixture STATIC ../../native-async/managed-fixture.cpp ../../native-async/apple/operations-fixture.cpp)
polyglue_add_module(swift-async-fixture ../../native-async/generated LANGUAGES cpp swift)
target_compile_options(swift-async-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-async-fixture PROPERTIES CXX_EXTENSIONS OFF)
