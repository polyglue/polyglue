cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleAudio LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ playback bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(apple-audio-fixture STATIC playback-fixture.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
set_target_properties(apple-audio-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(apple-audio-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(apple-audio-fixture PRIVATE polyglue::cpp)
target_compile_options(apple-audio-fixture PRIVATE -Wall -Wextra -Werror)
