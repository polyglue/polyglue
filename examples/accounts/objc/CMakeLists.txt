cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsObjc LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(../../generated/support/cmake/polyglue.cmake)

# Both modules of the app and the C++ implementation go into one library, where the repository finds the code of the domain.
add_library(accounts-core STATIC ../cpp/accounts.cpp)
polyglue_add_module(accounts-core ../domain/generated LANGUAGES cpp objc)
polyglue_add_module(accounts-core ../repository/generated LANGUAGES cpp objc)
target_include_directories(accounts-core PRIVATE ../cpp)
target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(accounts-check accounts-check.m)
target_compile_options(accounts-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(accounts-check PRIVATE accounts-core)
add_test(NAME accounts-check COMMAND accounts-check)
