cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsSwift LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE and POLYGLUE_REPOSITORY_CPP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_REPOSITORY_CPP_BUNDLE}/support" support)

# The C++ implementation and the C ABI of the repository module, which the Swift and Objective-C bindings call.
add_library(accounts-core STATIC ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(accounts-core PUBLIC "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" ../cpp)
target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(accounts-core PUBLIC polyglue::cpp)
