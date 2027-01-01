cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftResult LANGUAGES C CXX)

include(../../native-result/generated/support/cmake/polyglue.cmake)

add_library(swift-result-fixture STATIC ../../native-result/managed-fixture.cpp ../../native-result/login-provider.cpp ../../native-result/apple/login-fixture.cpp)
polyglue_add_module(swift-result-fixture ../../native-result/generated LANGUAGES cpp swift)
target_compile_options(swift-result-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-result-fixture PROPERTIES CXX_EXTENSIONS OFF)
