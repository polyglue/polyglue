cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccounts LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
include(../../generated/support/cmake/polyglue.cmake)

# The C++ check calls the generated interfaces of both modules, whose C++ implementation lives in accounts.cpp.
add_executable(accounts-check accounts-check.cpp accounts.cpp)
set_target_properties(accounts-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
polyglue_add_module(accounts-check ../domain/generated LANGUAGES cpp)
polyglue_add_module(accounts-check ../repository/generated LANGUAGES cpp)
target_link_libraries(accounts-check PRIVATE Threads::Threads)

if(MSVC)
    target_compile_options(accounts-check PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-check PRIVATE -Wall -Wextra -Werror)
endif()

add_test(NAME accounts-check COMMAND accounts-check)
