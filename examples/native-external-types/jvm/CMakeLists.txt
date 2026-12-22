cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoJvm LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")
set(POLYGLUE_KOTLIN_BUNDLE "" CACHE PATH "Directory containing the generated Kotlin bindings")
set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Directory containing the generated Java bindings")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_KOTLIN_BUNDLE OR NOT POLYGLUE_JAVA_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE, POLYGLUE_KOTLIN_BUNDLE and POLYGLUE_JAVA_BUNDLE to the generated bundles")
endif()

include("${POLYGLUE_KOTLIN_BUNDLE}/polyglue-integration.cmake")

# The app binary the generated Kotlin and Java load: the C++ location service with the app's GeoPoint adapter, and the JNI glue of both bindings.
add_library(geo_native SHARED ../src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp" "${POLYGLUE_JAVA_BUNDLE}/geo-java.cpp")
polyglue_attach_geo(geo_native)
target_include_directories(geo_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" ../include ../src)
set_target_properties(geo_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(geo_native PRIVATE /W4 /WX)
else()
    target_compile_options(geo_native PRIVATE -Wall -Wextra -Werror)
endif()
