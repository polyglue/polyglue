cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsKotlin LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_DOMAIN_KOTLIN_BUNDLE "" CACHE PATH "Directory containing the generated Kotlin bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")
set(POLYGLUE_REPOSITORY_KOTLIN_BUNDLE "" CACHE PATH "Directory containing the generated Kotlin bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_DOMAIN_KOTLIN_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_KOTLIN_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_DOMAIN_KOTLIN_BUNDLE, POLYGLUE_REPOSITORY_CPP_BUNDLE and POLYGLUE_REPOSITORY_KOTLIN_BUNDLE to the generated bundles")
endif()

include("${POLYGLUE_DOMAIN_KOTLIN_BUNDLE}/polyglue-integration.cmake")
include("${POLYGLUE_REPOSITORY_KOTLIN_BUNDLE}/polyglue-integration.cmake")

# The app binary the generated Kotlin loads: the C++ implementation and the JNI glue of both modules.
add_library(accounts_native SHARED ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
polyglue_attach_domain(accounts_native)
polyglue_attach_repository(accounts_native)
target_include_directories(accounts_native PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" ../cpp)
set_target_properties(accounts_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(accounts_native PRIVATE /W4 /WX)
else()
    target_compile_options(accounts_native PRIVATE -Wall -Wextra -Werror)
endif()
