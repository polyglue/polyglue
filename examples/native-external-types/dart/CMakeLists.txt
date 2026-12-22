cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoDart LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")
set(POLYGLUE_DART_BUNDLE "" CACHE PATH "Directory containing the generated Dart bindings")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_DART_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE and POLYGLUE_DART_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)
include("${POLYGLUE_DART_BUNDLE}/support/dart/dart-target.cmake")

# The app binary holds the C++ location service with its C++ GeoPoint adapter, the C ABI the generated C++ exports and the Dart glue, under the name the Dart support opens.
add_library(geo_native SHARED ../src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp" "${POLYGLUE_DART_BUNDLE}/geo-dart.cpp")
target_include_directories(geo_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_DART_BUNDLE}" ../include ../src)
target_link_libraries(geo_native PRIVATE polyglue::dart)
set_target_properties(geo_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(geo_native PRIVATE /W4 /WX)
else()
    target_compile_options(geo_native PRIVATE -Wall -Wextra -Werror)
endif()

# On macOS the Dart support opens the app binary as a framework, the shape Flutter gives a plugin's native code.
if(APPLE)
    set_target_properties(geo_native PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.geo-native)
endif()
