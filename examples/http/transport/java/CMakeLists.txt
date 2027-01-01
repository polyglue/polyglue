cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpTransportJava LANGUAGES C CXX)

include(../../../generated/support/cmake/polyglue.cmake)

# The app binary the generated Java loads: the C++ side of the transport check and the JNI bridge.
add_library(samples SHARED ../cpp/transport-fixture.cpp)
polyglue_add_module(samples ../generated LANGUAGES cpp java)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
