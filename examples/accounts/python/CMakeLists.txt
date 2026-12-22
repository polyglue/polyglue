cmake_minimum_required(VERSION 3.26)
project(PolyGlueAccountsPython LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(POLYGLUE_DOMAIN_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle of domain")
set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of domain")
set(POLYGLUE_REPOSITORY_PYTHON_BUNDLE "" CACHE PATH "Generated Python bundle of repository")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of repository")

if(NOT POLYGLUE_DOMAIN_PYTHON_BUNDLE OR NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_PYTHON_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_PYTHON_BUNDLE, POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_REPOSITORY_PYTHON_BUNDLE and POLYGLUE_REPOSITORY_CPP_BUNDLE to the generated bundles")
endif()

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include("${POLYGLUE_DOMAIN_PYTHON_BUNDLE}/polyglue-integration.cmake")
include("${POLYGLUE_REPOSITORY_PYTHON_BUNDLE}/polyglue-integration.cmake")

# The app binary is the one extension module of the accounts app: the glue of both modules and their C++ implementation.
Python3_add_library(accounts_native MODULE WITH_SOABI ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
polyglue_attach_domain(accounts_native)
polyglue_attach_repository(accounts_native)
target_include_directories(accounts_native PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" ../cpp)
set_target_properties(accounts_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(accounts_native PRIVATE /W4 /WX)
else()
    target_compile_options(accounts_native PRIVATE -Wall -Wextra -Werror)
endif()
