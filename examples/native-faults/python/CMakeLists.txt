cmake_minimum_required(VERSION 3.26)
project(PolyGluePythonFaults LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(POLYGLUE_PYTHON_BUNDLE "" CACHE PATH "Directory containing the generated Python bindings of the vault module")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the vault module")
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_PYTHON_BUNDLE}/polyglue-integration.cmake")

# The app binary is the extension module the generated Python imports: the C++ vault, the fault injector, its allocation operators and the controls the sweep reaches through ctypes.
Python3_add_library(vault_native MODULE WITH_SOABI ../vault-controls.cpp ../fault-operators.cpp)
polyglue_attach_vault(vault_native)
target_include_directories(vault_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" ..)
set_target_properties(vault_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(vault_native PRIVATE /W4 /WX)
else()
    target_compile_options(vault_native PRIVATE -Wall -Wextra -Werror)
endif()
