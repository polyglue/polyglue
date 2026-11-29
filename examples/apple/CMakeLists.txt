cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleFixture LANGUAGES C CXX)

set(POLYGLUE_SWIFT_BUNDLE "" CACHE PATH "Generated Swift bundle")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle")
add_subdirectory("${POLYGLUE_SWIFT_BUNDLE}/support" support)

add_library(apple-fixture STATIC ../native/calculator-interop.cpp)
set_target_properties(apple-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(apple-fixture PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(apple-fixture PRIVATE PolyGlue::cpp)

set(POLYGLUE_NOMINAL_CPP_BUNDLE "" CACHE PATH "Generated C++ enum and flags bundle")
if(POLYGLUE_NOMINAL_CPP_BUNDLE)
    add_library(apple-nominal-fixture STATIC ../nominal/modes-interop.cpp)
    set_target_properties(apple-nominal-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(apple-nominal-fixture PRIVATE "${POLYGLUE_NOMINAL_CPP_BUNDLE}")
    target_link_libraries(apple-nominal-fixture PRIVATE PolyGlue::cpp)
endif()
