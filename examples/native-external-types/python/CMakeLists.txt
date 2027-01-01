cmake_minimum_required(VERSION 3.26)
project(PolyGlueGeoPython LANGUAGES CXX)

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(../generated/support/cmake/polyglue.cmake)

# The app binary is the one extension module: the Python bridge, the C++ location service and its C++ GeoPoint adapter.
Python3_add_library(geo MODULE WITH_SOABI ../src/location-service.cpp)
polyglue_add_module(geo ../generated LANGUAGES cpp python)
target_include_directories(geo PRIVATE ../include)
set_target_properties(geo PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(geo PRIVATE /W4 /WX)
else()
    target_compile_options(geo PRIVATE -Wall -Wextra -Werror)
endif()
