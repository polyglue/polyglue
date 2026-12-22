cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsDart LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_DOMAIN_DART_BUNDLE "" CACHE PATH "Directory containing the generated Dart bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")
set(POLYGLUE_REPOSITORY_DART_BUNDLE "" CACHE PATH "Directory containing the generated Dart bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_DOMAIN_DART_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_DART_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_DOMAIN_DART_BUNDLE, POLYGLUE_REPOSITORY_CPP_BUNDLE and POLYGLUE_REPOSITORY_DART_BUNDLE to the generated bundles")
endif()

# The domain Dart bundle owns the shared support, and the repository Dart bundle includes the domain C header from it.
add_subdirectory("${POLYGLUE_DOMAIN_DART_BUNDLE}/support" support)
include("${POLYGLUE_DOMAIN_DART_BUNDLE}/support/dart/dart-target.cmake")

# The app binary the generated Dart opens: the C++ implementation and the Dart glue of both modules.
add_library(accounts-dart SHARED ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp" "${POLYGLUE_DOMAIN_DART_BUNDLE}/domain-dart.cpp" "${POLYGLUE_REPOSITORY_DART_BUNDLE}/repository-dart.cpp")
set_source_files_properties(../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_REPOSITORY_CPP_BUNDLE};${POLYGLUE_DOMAIN_CPP_BUNDLE}/include;${CMAKE_CURRENT_SOURCE_DIR}/../cpp")
set_source_files_properties("${POLYGLUE_DOMAIN_DART_BUNDLE}/domain-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_DOMAIN_DART_BUNDLE}/include")
set_source_files_properties("${POLYGLUE_REPOSITORY_DART_BUNDLE}/repository-dart.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_REPOSITORY_DART_BUNDLE};${POLYGLUE_DOMAIN_DART_BUNDLE}/include")
target_link_libraries(accounts-dart PRIVATE polyglue::cpp polyglue::dart)
set_target_properties(accounts-dart PROPERTIES OUTPUT_NAME accounts_native CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(accounts-dart PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.accounts-dart)
endif()

if(MSVC)
    target_compile_options(accounts-dart PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-dart PRIVATE -Wall -Wextra -Werror)
endif()
