cmake_minimum_required(VERSION 3.26)
project(PolyGlueAccountsPython LANGUAGES CXX)

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(../../generated/support/cmake/polyglue.cmake)

# The app binary is the one extension module of the accounts app: the bridge of both modules and their C++ implementation.
Python3_add_library(samples MODULE WITH_SOABI ../cpp/accounts.cpp)
polyglue_add_module(samples ../domain/generated LANGUAGES cpp python)
polyglue_add_module(samples ../repository/generated LANGUAGES cpp python)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(MSVC)
    target_compile_options(samples PRIVATE /W4 /WX)
else()
    target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
endif()
