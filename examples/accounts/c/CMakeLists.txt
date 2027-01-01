cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsC LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
include(../../generated/support/cmake/polyglue.cmake)

# The C++ implementation of the repository with the generated code of both modules, which the C check calls through the generated C headers.
add_library(accounts-core STATIC ../cpp/accounts.cpp)
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(accounts-core PRIVATE ../cpp)
polyglue_add_module(accounts-core ../domain/generated LANGUAGES c)
polyglue_add_module(accounts-core ../repository/generated LANGUAGES c)

add_executable(accounts-c accounts-check.c)
set_target_properties(accounts-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(accounts-c PRIVATE accounts-core Threads::Threads)
add_test(NAME accounts-c COMMAND accounts-c)

if(MSVC)
    target_compile_options(accounts-core PRIVATE /W4 /WX)
    target_compile_options(accounts-c PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
    target_compile_options(accounts-c PRIVATE -Wall -Wextra -Werror)
endif()
