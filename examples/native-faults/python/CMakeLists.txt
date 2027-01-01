cmake_minimum_required(VERSION 3.26)
project(PolyGluePythonFaults LANGUAGES C CXX)

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(../generated/support/cmake/polyglue.cmake)

# The app binary is the extension module the generated Python imports: the C++ vault, the fault injector, its allocation operators and the controls the sweep reaches through ctypes.
Python3_add_library(strongbox MODULE WITH_SOABI ../vault-controls.cpp ../fault-operators.cpp)
polyglue_add_module(strongbox ../generated LANGUAGES cpp python)
set_target_properties(strongbox PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(strongbox PRIVATE /W4 /WX)
else()
    target_compile_options(strongbox PRIVATE -Wall -Wextra -Werror)
endif()
