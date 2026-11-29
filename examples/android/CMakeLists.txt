cmake_minimum_required(VERSION 3.25)
project(polyglue_android_fixture LANGUAGES C CXX)

add_subdirectory("${POLYGLUE_KOTLIN_BUNDLE}/support" support)
include("${POLYGLUE_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")
add_library(nominal-fixture OBJECT ../nominal/modes-interop.cpp)
target_include_directories(nominal-fixture PRIVATE "${POLYGLUE_NOMINAL_CPP_BUNDLE}")
target_link_libraries(nominal-fixture PRIVATE PolyGlue::cpp)
target_compile_options(nominal-fixture PRIVATE -Wall -Wextra -Werror)

add_library(android-fixture SHARED
    "${POLYGLUE_KOTLIN_BUNDLE}/polyglue-kotlin.cpp"
    "${POLYGLUE_NOMINAL_KOTLIN_BUNDLE}/polyglue-kotlin.cpp"
    ../native/calculator-interop.cpp
    calculator-fixture.cpp
    nominal-fixture.cpp
)
target_include_directories(android-fixture PRIVATE
    "${POLYGLUE_CPP_BUNDLE}"
    ../native
)
target_link_libraries(android-fixture PRIVATE PolyGlue::cpp PolyGlue::jni nominal-fixture)
target_compile_options(android-fixture PRIVATE -Wall -Wextra -Werror)
