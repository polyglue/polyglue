cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoCSharp LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_CSHARP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE and POLYGLUE_CSHARP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)
include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")

# The app binary the generated C# loads with P/Invoke: the C++ location service with its C++ GeoPoint adapter and the C# glue.
add_library(geo_native SHARED ../src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp" "${POLYGLUE_CSHARP_BUNDLE}/geo-csharp.cpp")
target_include_directories(geo_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_CSHARP_BUNDLE}" ../include ../src)
target_link_libraries(geo_native PRIVATE polyglue::csharp)
set_target_properties(geo_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(geo_native PRIVATE /W4 /WX)
else()
    target_compile_options(geo_native PRIVATE -Wall -Wextra -Werror)
endif()
