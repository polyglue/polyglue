cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_pairs LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of conformance/pairs")
set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of conformance/pairs")
set(POLYGLUE_KOTLIN_BUNDLE "" CACHE PATH "Generated Kotlin bundle of conformance/pairs")

add_subdirectory("${POLYGLUE_KOTLIN_BUNDLE}/support" support)
include("${POLYGLUE_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")

# The app binary takes its default name from the module. The $<0:> expression keeps multi-config generators from adding a configuration folder.
add_library(pairs_native SHARED ../c/c-buffer-consumer.c ../c/c-buffer-partner.c ../c/c-clerk.c ../c/c-consumer.c ../c/c-flow-consumer.c ../c/c-flow-partner.c ../c/c-model-consumer.c ../c/c-model-partner.c ../c/c-object-consumer.c ../c/c-object-partner.c ../c/c-objects.c ../c/c-partner.c ../c/c-slot-consumer.c ../c/c-slot-partner.c ../c/c-stamp-consumer.c ../c/c-stamp-partner.c ../cpp/roster.cpp "${POLYGLUE_CPP_BUNDLE}/pairs.cpp" "${POLYGLUE_JAVA_BUNDLE}/pairs-java.cpp" "${POLYGLUE_KOTLIN_BUNDLE}/pairs-kotlin.cpp")
target_include_directories(pairs_native PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(pairs_native PRIVATE polyglue::cpp polyglue::jni)
set_target_properties(pairs_native PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(pairs_native PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(pairs_native PRIVATE -Wall -Wextra -Werror)
    # Strict C11 hides the POSIX sleep and threads that the C host uses.
    target_compile_definitions(pairs_native PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
endif()
