cmake_minimum_required(VERSION 3.25)
project(PolyGlueLedger LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings")

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)
include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")

# The app binary the generated C# loads with P/Invoke: the C++ ledger, the static operations and the C# glue. Its name is ledger_native, the default for the ledger module.
add_library(ledger_native SHARED ledger.cpp "${POLYGLUE_CPP_BUNDLE}/ledger.cpp" "${POLYGLUE_CSHARP_BUNDLE}/ledger-csharp.cpp")
target_include_directories(ledger_native PRIVATE "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_CSHARP_BUNDLE}")
target_link_libraries(ledger_native PRIVATE polyglue::csharp)
set_target_properties(ledger_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(ledger_native PRIVATE /W4 /WX)
else()
    target_compile_options(ledger_native PRIVATE -Wall -Wextra -Werror)
endif()
