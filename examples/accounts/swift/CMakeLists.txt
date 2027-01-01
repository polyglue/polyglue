cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsSwift LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The C++ implementation and the C ABI of the repository module, which the Swift code calls.
add_library(accounts-core STATIC ../cpp/accounts.cpp)
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
polyglue_add_module(accounts-core ../domain/generated LANGUAGES cpp swift)
polyglue_add_module(accounts-core ../repository/generated LANGUAGES cpp swift)
target_include_directories(accounts-core PRIVATE ../cpp)
target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
