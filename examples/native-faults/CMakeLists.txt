cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeFaults LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ fault sweep" OFF)
option(POLYGLUE_SWIFT_SAMPLE "Build the C++ vault and fault controls the Swift sweep links" OFF)
include(generated/support/cmake/polyglue.cmake)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(vault-sweep vault-sweep.cpp fault-operators.cpp)
    set_target_properties(vault-sweep PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    polyglue_add_module(vault-sweep generated LANGUAGES c)
    add_test(NAME vault-sweep COMMAND vault-sweep)
endif()

# The C++ vault, the fault injector and the controls a Swift sweep calls through the VaultFaults module, which the Swift workflow links into its sweep.
if(POLYGLUE_SWIFT_SAMPLE)
    add_library(vault-faults STATIC apple/vault-faults.cpp fault-operators.cpp)
    set_target_properties(vault-faults PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(vault-faults PRIVATE .)
    target_compile_options(vault-faults PRIVATE -Wall -Wextra -Werror)
    polyglue_add_module(vault-faults generated LANGUAGES cpp swift)
endif()
