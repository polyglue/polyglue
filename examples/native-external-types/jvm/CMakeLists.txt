cmake_minimum_required(VERSION 3.25)
project(PolyGlueGeoJvm LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated Kotlin and Java load: the C++ location service with the app's GeoPoint adapter, and the JNI bridge of both bindings.
add_library(geo SHARED ../src/location-service.cpp)
polyglue_add_module(geo ../generated LANGUAGES cpp java kotlin)
target_include_directories(geo PRIVATE ../include ../src)
set_target_properties(geo PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(geo PRIVATE /W4 /WX)
else()
    target_compile_options(geo PRIVATE -Wall -Wextra -Werror)
endif()
