cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleAudio LANGUAGES C CXX)

include(../../audio/generated/support/cmake/polyglue.cmake)

add_library(apple-audio-fixture STATIC playback-fixture.cpp)
set_target_properties(apple-audio-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
polyglue_add_module(apple-audio-fixture ../../audio/generated LANGUAGES cpp swift)
target_compile_options(apple-audio-fixture PRIVATE -Wall -Wextra -Werror)
