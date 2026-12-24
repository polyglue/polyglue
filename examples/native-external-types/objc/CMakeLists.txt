cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoObjc LANGUAGES C CXX OBJC OBJCXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")
set(POLYGLUE_OBJC_BUNDLE "" CACHE PATH "Directory containing the generated Objective-C bindings")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_OBJC_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE and POLYGLUE_OBJC_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)
include("${POLYGLUE_OBJC_BUNDLE}/support/objc/objc-target.cmake")
set(polyglue_warnings -Wall -Wextra -Werror)

# The C++ location service with the app's C++ GeoPoint adapter, and the C ABI the generated C++ exports.
add_library(geo-core STATIC ../src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp")
target_include_directories(geo-core PRIVATE "${POLYGLUE_CPP_BUNDLE}" ../include ../src)
target_link_libraries(geo-core PUBLIC polyglue::cpp)
target_compile_options(geo-core PRIVATE ${polyglue_warnings})
set_target_properties(geo-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

# The generated bindings convert the app's classes through their adapters, so they find the app's headers.
file(GLOB generated_sources CONFIGURE_DEPENDS "${POLYGLUE_OBJC_BUNDLE}/objc/*.mm")
add_library(geo-objc-bindings STATIC ${generated_sources} MAPDistance.m MAPDistanceAdapter.m MAPGeoPoint.m MAPGeoPointAdapter.m MAPMarker.m MAPMarkerAdapter.m MAPMarkerHandle.m)
target_include_directories(geo-objc-bindings PUBLIC "${POLYGLUE_OBJC_BUNDLE}/objc" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(geo-objc-bindings PRIVATE -fobjc-arc ${polyglue_warnings})
target_link_libraries(geo-objc-bindings PUBLIC polyglue::objc)
set_target_properties(geo-objc-bindings PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(geo-objc geo-check.m MAPEastTracker.m MAPLastMarkerPicker.m MAPTripOdometer.m)
target_compile_options(geo-objc PRIVATE -fobjc-arc ${polyglue_warnings})
target_link_libraries(geo-objc PRIVATE geo-objc-bindings geo-core)
