cmake_minimum_required(VERSION 3.25)
project(PolyGlueSwiftValueLists LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ value-list bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(swift-value-lists-fixture STATIC list-provider.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
target_include_directories(swift-value-lists-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(swift-value-lists-fixture PRIVATE PolyGlue::cpp)
target_compile_options(swift-value-lists-fixture PRIVATE -Wall -Wextra -Werror)
set_target_properties(swift-value-lists-fixture PROPERTIES CXX_EXTENSIONS OFF)
