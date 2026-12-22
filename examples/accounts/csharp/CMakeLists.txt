cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsCSharp LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_DOMAIN_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")
set(POLYGLUE_REPOSITORY_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_DOMAIN_CSHARP_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_CSHARP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_DOMAIN_CSHARP_BUNDLE, POLYGLUE_REPOSITORY_CPP_BUNDLE and POLYGLUE_REPOSITORY_CSHARP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_REPOSITORY_CPP_BUNDLE}/support" support)
include("${POLYGLUE_REPOSITORY_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")

# The app binary the generated C# loads with P/Invoke: the C++ implementation and the C# glue of both modules, so they share one runtime.
add_library(accounts_native SHARED ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp" "${POLYGLUE_DOMAIN_CSHARP_BUNDLE}/domain-csharp.cpp" "${POLYGLUE_REPOSITORY_CSHARP_BUNDLE}/repository-csharp.cpp")
target_include_directories(accounts_native PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" "${POLYGLUE_DOMAIN_CSHARP_BUNDLE}" "${POLYGLUE_REPOSITORY_CSHARP_BUNDLE}" ../cpp)
target_link_libraries(accounts_native PRIVATE polyglue::csharp)
set_target_properties(accounts_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(accounts_native PRIVATE /W4 /WX)
else()
    target_compile_options(accounts_native PRIVATE -Wall -Wextra -Werror)
endif()
