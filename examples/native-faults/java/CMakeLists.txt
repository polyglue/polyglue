cmake_minimum_required(VERSION 3.25)
project(PolyGlueJavaFaults LANGUAGES C CXX)

set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Directory containing the generated Java bindings of the vault module")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the vault module")
include("${POLYGLUE_JAVA_BUNDLE}/polyglue-integration.cmake")

# The app binary the generated Java loads: the C++ vault, the JNI fault injector and the JNI glue.
add_library(vault_native SHARED vault-faults.cpp)
polyglue_attach_vault(vault_native)
target_include_directories(vault_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" .. .)
set_target_properties(vault_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(vault_native PRIVATE /W4 /WX)
else()
    target_compile_options(vault_native PRIVATE -Wall -Wextra -Werror)
endif()
