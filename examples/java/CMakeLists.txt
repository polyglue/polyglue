cmake_minimum_required(VERSION 3.25)
project(polyglue_java_example LANGUAGES C CXX)

set(POLYGLUE_LEDGER_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of examples/java")
set(POLYGLUE_LEDGER_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/java")

add_subdirectory("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support" support)
include("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support/jni/jni-target.cmake")

if(MSVC)
    set(polyglue_warnings /W4 /WX)
else()
    set(polyglue_warnings -Wall -Wextra -Werror)
endif()

add_library(ledger-fixture OBJECT cpp/ledger.cpp "${POLYGLUE_LEDGER_CPP_BUNDLE}/ledger.cpp")
target_include_directories(ledger-fixture PRIVATE "${POLYGLUE_LEDGER_CPP_BUNDLE}")
target_link_libraries(ledger-fixture PRIVATE polyglue::cpp)
target_compile_options(ledger-fixture PRIVATE ${polyglue_warnings})
set_target_properties(ledger-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

# The app binary takes the name the generated support loads, ledger_native by default for the ledger module. The $<0:> expression keeps multi-config generators from adding a configuration folder, so every host finds the library in one place.
add_library(ledger_native SHARED "${POLYGLUE_LEDGER_JAVA_BUNDLE}/ledger-java.cpp")
target_link_libraries(ledger_native PRIVATE polyglue::cpp polyglue::jni ledger-fixture)
target_compile_options(ledger_native PRIVATE ${polyglue_warnings})
set_target_properties(ledger_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
