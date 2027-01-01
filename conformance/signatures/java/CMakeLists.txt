cmake_minimum_required(VERSION 3.25)
project(PolyGlueSignaturesJava LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated Java loads: the C++ survey provider, its C++ bridge and the JNI bridge.
add_library(atlas SHARED ../cpp/survey.cpp)
polyglue_add_module(atlas ../generated LANGUAGES cpp java)
set_target_properties(atlas PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(atlas PRIVATE /W4 /WX)
else()
    target_compile_options(atlas PRIVATE -Wall -Wextra -Werror)
endif()
