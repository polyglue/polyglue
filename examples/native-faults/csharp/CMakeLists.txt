cmake_minimum_required(VERSION 3.25)
project(PolyGlueCSharpFaults LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of the vault module")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of the vault module")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_CSHARP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE and POLYGLUE_CSHARP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)
include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")

# The app binary the generated C# loads with P/Invoke: the C++ vault, its C# glue, the fault injector with its allocation operators and the controls the sweep calls.
add_library(vault_native SHARED ../vault-controls.cpp ../fault-operators.cpp "${POLYGLUE_CSHARP_BUNDLE}/vault-csharp.cpp")
target_include_directories(vault_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_CSHARP_BUNDLE}" ..)
target_link_libraries(vault_native PRIVATE polyglue::csharp)
set_target_properties(vault_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

# The .NET host loads libstdc++ into the global scope before the app binary, so on Linux the binary binds its own calls to its own allocation operators, as every Windows DLL does.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(vault_native PRIVATE "-Wl,-Bsymbolic-functions")
endif()

if(MSVC)
    target_compile_options(vault_native PRIVATE /W4 /WX)
else()
    target_compile_options(vault_native PRIVATE -Wall -Wextra -Werror)
endif()
