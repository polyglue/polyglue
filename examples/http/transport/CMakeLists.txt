cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpTransport LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The C++ side of the transport check, which every managed host links next to its own generated bindings.
add_library(transport-core STATIC cpp/transport-fixture.cpp)
set_target_properties(transport-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(transport-core PRIVATE cpp)
polyglue_add_module(transport-core generated LANGUAGES cpp swift)

if(MSVC)
    target_compile_options(transport-core PRIVATE /W4 /WX)
else()
    target_compile_options(transport-core PRIVATE -Wall -Wextra -Werror)
endif()
