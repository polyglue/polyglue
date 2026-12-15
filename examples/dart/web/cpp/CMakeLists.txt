cmake_minimum_required(VERSION 3.25)
project(PolyGlueJournalDart LANGUAGES C CXX)

# The journal checks run natively too, so the same Dart library proves both sides of the conditional exports. The atlas Dart bundle owns the shared support.
set(POLYGLUE_ATLAS_DART_BUNDLE "" CACHE PATH "Generated Dart bundle of the atlas module")
set(POLYGLUE_JOURNAL_DART_BUNDLE "" CACHE PATH "Generated Dart bundle of the journal module")
set(POLYGLUE_ATLAS_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of the atlas module")
set(POLYGLUE_JOURNAL_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of the journal module")

add_subdirectory("${POLYGLUE_ATLAS_DART_BUNDLE}/support" support)
include("${POLYGLUE_ATLAS_DART_BUNDLE}/support/dart/dart-target.cmake")

add_library(journal-dart SHARED journal.cpp "${POLYGLUE_JOURNAL_CPP_BUNDLE}/journal.cpp" "${POLYGLUE_ATLAS_CPP_BUNDLE}/include/app/atlas/atlas.cpp" "${POLYGLUE_ATLAS_DART_BUNDLE}/atlas-dart.cpp" "${POLYGLUE_JOURNAL_DART_BUNDLE}/journal-dart.cpp")
set_source_files_properties(journal.cpp "${POLYGLUE_JOURNAL_CPP_BUNDLE}/journal.cpp" "${POLYGLUE_ATLAS_CPP_BUNDLE}/include/app/atlas/atlas.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_JOURNAL_CPP_BUNDLE};${POLYGLUE_ATLAS_CPP_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_ATLAS_DART_BUNDLE}/atlas-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_ATLAS_DART_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_JOURNAL_DART_BUNDLE}/journal-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_JOURNAL_DART_BUNDLE};${POLYGLUE_ATLAS_DART_BUNDLE}/include")
target_link_libraries(journal-dart PRIVATE polyglue::cpp polyglue::dart)
set_target_properties(journal-dart PROPERTIES OUTPUT_NAME journal_native CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(journal-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.journal-dart)
endif()

if(MSVC)
    target_compile_options(journal-dart PRIVATE /W4 /WX)
else()
    target_compile_options(journal-dart PRIVATE -Wall -Wextra -Werror)
endif()
