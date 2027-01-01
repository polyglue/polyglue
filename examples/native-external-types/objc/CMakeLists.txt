cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoObjc LANGUAGES C CXX OBJC OBJCXX)

include(../generated/support/cmake/polyglue.cmake)
set(warnings -Wall -Wextra -Werror)

# The location service, the C++ GeoPoint adapter of the app and the generated code, which converts the classes of the app through their adapters and so finds their headers.
add_library(geo-core STATIC ../src/location-service.cpp MAPDistance.m MAPDistanceAdapter.m MAPGeoPoint.m MAPGeoPointAdapter.m MAPMarker.m MAPMarkerAdapter.m MAPMarkerHandle.m)
polyglue_add_module(geo-core ../generated LANGUAGES cpp objc)
target_include_directories(geo-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE ../include ../src)
target_compile_options(geo-core PRIVATE ${warnings} "$<$<COMPILE_LANGUAGE:OBJC,OBJCXX>:-fobjc-arc>")
set_target_properties(geo-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(geo-objc geo-check.m MAPEastTracker.m MAPLastMarkerPicker.m MAPTripOdometer.m)
target_compile_options(geo-objc PRIVATE -fobjc-arc ${warnings})
target_link_libraries(geo-objc PRIVATE geo-core)
