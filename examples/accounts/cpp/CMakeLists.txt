cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccounts LANGUAGES C CXX)

enable_testing()

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE and POLYGLUE_REPOSITORY_CPP_BUNDLE to the generated bundles")
endif()

find_package(Threads REQUIRED)
include("${POLYGLUE_DOMAIN_CPP_BUNDLE}/polyglue-integration.cmake")
include("${POLYGLUE_REPOSITORY_CPP_BUNDLE}/polyglue-integration.cmake")

# The C++ check calls the generated interfaces of both modules, whose C++ implementation lives in accounts.cpp.
add_executable(accounts-check accounts-check.cpp accounts.cpp)
set_target_properties(accounts-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
polyglue_attach_domain(accounts-check)
polyglue_attach_repository(accounts-check)
target_link_libraries(accounts-check PRIVATE Threads::Threads)

if(MSVC)
    target_compile_options(accounts-check PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-check PRIVATE -Wall -Wextra -Werror)
endif()

add_test(NAME accounts-check COMMAND accounts-check)
