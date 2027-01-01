cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeUuid LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ uuid consumer" OFF)
include(generated/support/cmake/polyglue.cmake)

add_library(ledger-example STATIC)
polyglue_add_module(ledger-example generated LANGUAGES c)

add_executable(ledger-c ledger-c.c)
set_target_properties(ledger-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(ledger-c PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(ledger-c PRIVATE ledger-example)
add_test(NAME ledger-c COMMAND ledger-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(ledger-cpp ledger-cpp.cpp)
    set_target_properties(ledger-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(ledger-cpp PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(ledger-cpp PRIVATE ledger-example)
    add_test(NAME ledger-cpp COMMAND ledger-cpp)
endif()
