cmake_minimum_required(VERSION 3.25)
project(polyglue_android_fixture LANGUAGES C CXX)

add_subdirectory("${POLYGLUE_KOTLIN_BUNDLE}/support" support)
include("${POLYGLUE_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")
add_library(android-fixture SHARED
    "${POLYGLUE_KOTLIN_BUNDLE}/polyglue-kotlin.cpp"
    ../native/calculator-interop.cpp
    calculator-fixture.cpp
)
target_include_directories(android-fixture PRIVATE
    "${POLYGLUE_CPP_BUNDLE}"
    ../native
)
target_link_libraries(android-fixture PRIVATE PolyGlue::cpp PolyGlue::jni)
target_compile_options(android-fixture PRIVATE -Wall -Wextra -Werror)
