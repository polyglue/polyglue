cmake_minimum_required(VERSION 3.26)
project(atelier-python LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(POLYGLUE_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle of atelier")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of atelier")
set(POLYGLUE_FRAMING_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle of framing")
set(POLYGLUE_FRAMING_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of framing")
set(POLYGLUE_CAMERA_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle of camera")
set(POLYGLUE_CAMERA_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of camera")

if(NOT POLYGLUE_PYTHON_BUNDLE OR NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_FRAMING_PYTHON_BUNDLE OR NOT POLYGLUE_FRAMING_CPP_BUNDLE OR NOT POLYGLUE_CAMERA_PYTHON_BUNDLE OR NOT POLYGLUE_CAMERA_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_PYTHON_BUNDLE, POLYGLUE_CPP_BUNDLE, POLYGLUE_FRAMING_PYTHON_BUNDLE, POLYGLUE_FRAMING_CPP_BUNDLE, POLYGLUE_CAMERA_PYTHON_BUNDLE and POLYGLUE_CAMERA_CPP_BUNDLE to the generated bundles")
endif()

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")
include("${POLYGLUE_FRAMING_PYTHON_BUNDLE}/polyglue-integration.cmake")
include("${POLYGLUE_CAMERA_PYTHON_BUNDLE}/polyglue-integration.cmake")

# The app binary is the one extension module of the app, named in polyglue.yaml. It holds the glue and the C++ implementation of every module, so all of them share one embedded core. It is built outside the generated bundles, so generating again never meets files it does not own.
Python3_add_library(atelier_native MODULE WITH_SOABI cpp/studio.cpp framing/cpp/frame.cpp "${POLYGLUE_CPP_BUNDLE}/atelier.cpp" "${POLYGLUE_FRAMING_CPP_BUNDLE}/include/framing/framing.cpp" ../camera/cpp/image-processor.cpp "${POLYGLUE_CAMERA_CPP_BUNDLE}/camera.cpp")
polyglue_attach_atelier(atelier_native)
polyglue_attach_framing(atelier_native)
polyglue_attach_camera(atelier_native)
target_include_directories(atelier_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_FRAMING_CPP_BUNDLE}/include" "${POLYGLUE_CAMERA_CPP_BUNDLE}" ../camera/cpp)
set_target_properties(atelier_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(atelier_native PRIVATE /W4 /WX)
else()
    target_compile_options(atelier_native PRIVATE -Wall -Wextra -Werror)
endif()
