cmake_minimum_required(VERSION 3.26)
project(PolyGlueGeoPython LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(POLYGLUE_PYTHON_BUNDLE "" CACHE PATH "Directory containing the generated Python bindings")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")

if(NOT POLYGLUE_PYTHON_BUNDLE OR NOT POLYGLUE_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_PYTHON_BUNDLE and POLYGLUE_CPP_BUNDLE to the generated bundles")
endif()

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")

# The app binary is the one extension module: the Python glue, the C++ location service and its C++ GeoPoint adapter.
Python3_add_library(geo_native MODULE WITH_SOABI ../src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp")
polyglue_attach_geo(geo_native)
target_include_directories(geo_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" ../include ../src)
set_target_properties(geo_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(geo_native PRIVATE /W4 /WX)
else()
    target_compile_options(geo_native PRIVATE -Wall -Wextra -Werror)
endif()
