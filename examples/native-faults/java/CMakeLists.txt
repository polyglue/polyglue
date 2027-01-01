cmake_minimum_required(VERSION 3.25)
project(PolyGlueJavaFaults LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated Java loads: the C++ vault, the JNI fault injector and the JNI bridge.
add_library(strongbox SHARED vault-faults.cpp)
polyglue_add_module(strongbox ../generated LANGUAGES cpp java)
target_include_directories(strongbox PRIVATE ..)
set_target_properties(strongbox PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(strongbox PRIVATE /W4 /WX)
else()
    target_compile_options(strongbox PRIVATE -Wall -Wextra -Werror)
endif()
