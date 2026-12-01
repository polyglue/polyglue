cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftResult LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ result bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(swift-result-fixture STATIC ../../native-result/managed-fixture.cpp ../../native-result/login-provider.cpp ../../native-result/apple/login-fixture.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
target_include_directories(swift-result-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(swift-result-fixture PRIVATE polyglue::cpp)
target_compile_options(swift-result-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-result-fixture PROPERTIES CXX_EXTENSIONS OFF)
