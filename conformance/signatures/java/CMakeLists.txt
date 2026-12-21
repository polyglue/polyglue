cmake_minimum_required(VERSION 3.25)
project(PolyGlueSignaturesJava LANGUAGES C CXX)

set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Directory containing the generated Java bindings of the atlas module")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the atlas module")
include("${POLYGLUE_JAVA_BUNDLE}/polyglue-integration.cmake")

# The app binary the generated Java loads: the C++ survey provider, its C++ glue and the JNI glue.
add_library(atlas_native SHARED ../cpp/survey.cpp "${POLYGLUE_CPP_BUNDLE}/atlas.cpp")
polyglue_attach_atlas(atlas_native)
target_include_directories(atlas_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" ../cpp)
set_target_properties(atlas_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(atlas_native PRIVATE /W4 /WX)
else()
    target_compile_options(atlas_native PRIVATE -Wall -Wextra -Werror)
endif()
