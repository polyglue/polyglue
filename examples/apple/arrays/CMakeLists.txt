cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftArrays LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ array bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(swift-arrays-fixture STATIC ../../native-arrays/array-provider.cpp ../../native-arrays/apple/arrays-fixture.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
target_include_directories(swift-arrays-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(swift-arrays-fixture PRIVATE polyglue::cpp)
target_compile_options(swift-arrays-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-arrays-fixture PROPERTIES CXX_EXTENSIONS OFF)
