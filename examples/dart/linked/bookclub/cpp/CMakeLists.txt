cmake_minimum_required(VERSION 3.25)
project(PolyGlueLinkedDart LANGUAGES C CXX)

# The shelf Dart bundle owns the shared support, and the bookclub Dart bundle includes the shelf C header from it.
set(POLYGLUE_SHELF_DART_BUNDLE "" CACHE PATH "Generated Dart bundle of the shelf module")
set(POLYGLUE_BOOKCLUB_DART_BUNDLE "" CACHE PATH "Generated Dart bundle of the book club module")
set(POLYGLUE_SHELF_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of the shelf module")
set(POLYGLUE_BOOKCLUB_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of the book club module")
set(POLYGLUE_STAMPS_DART_BUNDLE "" CACHE PATH "Generated Dart bundle of the stamps module")

add_subdirectory("${POLYGLUE_SHELF_DART_BUNDLE}/support" support)
include("${POLYGLUE_SHELF_DART_BUNDLE}/support/dart/dart-target.cmake")

# One shared library holds the Dart glue of every module, so the Dart check reaches the shelf types through the book club module and the stamps module on its own.
add_library(linked-dart SHARED desk.cpp "${POLYGLUE_BOOKCLUB_CPP_BUNDLE}/bookclub.cpp" "${POLYGLUE_SHELF_DART_BUNDLE}/shelf-dart.cpp" "${POLYGLUE_BOOKCLUB_DART_BUNDLE}/bookclub-dart.cpp" "${POLYGLUE_STAMPS_DART_BUNDLE}/stamps-dart.cpp")
set_source_files_properties(desk.cpp "${POLYGLUE_BOOKCLUB_CPP_BUNDLE}/bookclub.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_BOOKCLUB_CPP_BUNDLE};${POLYGLUE_SHELF_CPP_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_SHELF_DART_BUNDLE}/shelf-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_SHELF_DART_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_BOOKCLUB_DART_BUNDLE}/bookclub-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_BOOKCLUB_DART_BUNDLE};${POLYGLUE_SHELF_DART_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_STAMPS_DART_BUNDLE}/stamps-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_STAMPS_DART_BUNDLE}")
target_link_libraries(linked-dart PRIVATE polyglue::cpp polyglue::dart)
set_target_properties(linked-dart PROPERTIES OUTPUT_NAME linked_native CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(linked-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.linked-dart)
endif()

if(MSVC)
    target_compile_options(linked-dart PRIVATE /W4 /WX)
else()
    target_compile_options(linked-dart PRIVATE -Wall -Wextra -Werror)
endif()
