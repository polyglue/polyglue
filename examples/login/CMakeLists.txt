cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpLogin LANGUAGES C CXX)

find_package(CURL 7.84 REQUIRED)
add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)
include("${POLYGLUE_DART_BUNDLE}/support/dart/dart-target.cmake")

add_library(login-dart SHARED login-provider.cpp http-login-worker.cpp "${POLYGLUE_DART_BUNDLE}/polyglue-dart.cpp")
target_include_directories(login-dart PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_DART_BUNDLE}")
target_compile_options(login-dart PRIVATE -Wall -Wextra -Werror)
target_link_libraries(login-dart PRIVATE PolyGlue::dart CURL::libcurl)
set_target_properties(login-dart PROPERTIES CXX_EXTENSIONS OFF)
