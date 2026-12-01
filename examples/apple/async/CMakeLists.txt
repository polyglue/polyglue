cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftAsync LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ async bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(swift-async-fixture STATIC ../../native-async/managed-fixture.cpp ../../native-async/apple/operations-fixture.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
target_include_directories(swift-async-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(swift-async-fixture PRIVATE PolyGlue::cpp)
target_compile_options(swift-async-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-async-fixture PROPERTIES CXX_EXTENSIONS OFF)
