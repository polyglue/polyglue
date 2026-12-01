cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftOptional LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ optional bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(swift-optional-fixture STATIC ../../native-optional/managed-fixture.cpp ../../native-optional/apple/preferences-fixture.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
target_include_directories(swift-optional-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(swift-optional-fixture PRIVATE PolyGlue::cpp)
target_compile_options(swift-optional-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-optional-fixture PROPERTIES CXX_EXTENSIONS OFF)
