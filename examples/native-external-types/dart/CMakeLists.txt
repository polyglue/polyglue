cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoDart LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary holds the C++ location service with its C++ GeoPoint adapter and the Dart bridge, under the name the Dart support opens.
add_library(geo SHARED ../src/location-service.cpp)
polyglue_add_module(geo ../generated LANGUAGES cpp dart)
target_include_directories(geo PRIVATE ../include ../src)
set_target_properties(geo PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(geo PRIVATE /W4 /WX)
else()
    target_compile_options(geo PRIVATE -Wall -Wextra -Werror)
endif()

# On macOS the Dart support opens the app binary as a framework, the shape Flutter gives a plugin's native code.
if(APPLE)
    set_target_properties(geo PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.geo)
endif()
