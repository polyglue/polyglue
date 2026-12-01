cmake_minimum_required(VERSION 3.26)
project(atelier-python LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(POLYGLUE_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle")

if(NOT POLYGLUE_PYTHON_BUNDLE OR NOT POLYGLUE_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_PYTHON_BUNDLE and POLYGLUE_CPP_BUNDLE to the generated bundles")
endif()

find_package(Python3 3.14 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")

# The extension module holds the generated glue, the C++ implementation and the static factories, so all of them share one embedded core. It is built outside the generated bundle, so generating again never meets files it does not own.
Python3_add_library(atelier_native MODULE WITH_SOABI cpp/studio.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
polyglue_attach_atelier(atelier_native)
target_include_directories(atelier_native PRIVATE "${POLYGLUE_CPP_BUNDLE}")
set_target_properties(atelier_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(atelier_native PRIVATE /W4 /WX)
else()
    target_compile_options(atelier_native PRIVATE -Wall -Wextra -Werror)
endif()
