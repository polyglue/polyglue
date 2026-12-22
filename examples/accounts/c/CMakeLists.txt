cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsC LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_DOMAIN_C_BUNDLE "" CACHE PATH "Directory containing the generated C bindings of domain")
set(POLYGLUE_REPOSITORY_C_BUNDLE "" CACHE PATH "Directory containing the generated C bindings of repository")
set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")

if(NOT POLYGLUE_DOMAIN_C_BUNDLE OR NOT POLYGLUE_REPOSITORY_C_BUNDLE OR NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_C_BUNDLE, POLYGLUE_REPOSITORY_C_BUNDLE, POLYGLUE_DOMAIN_CPP_BUNDLE and POLYGLUE_REPOSITORY_CPP_BUNDLE to the generated bundles")
endif()

find_package(Threads REQUIRED)
add_subdirectory("${POLYGLUE_REPOSITORY_CPP_BUNDLE}/support" support)

# The C++ implementation and the C ABI of the repository module, which the C check calls through the generated C header.
add_library(accounts-core STATIC ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(accounts-core PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" ../cpp)
target_link_libraries(accounts-core PUBLIC polyglue::cpp)

add_executable(accounts-c accounts-check.c)
set_target_properties(accounts-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(accounts-c PRIVATE "${POLYGLUE_DOMAIN_C_BUNDLE}/include" "${POLYGLUE_REPOSITORY_C_BUNDLE}")
target_link_libraries(accounts-c PRIVATE accounts-core Threads::Threads)
add_test(NAME accounts-c COMMAND accounts-c)

if(MSVC)
    target_compile_options(accounts-core PRIVATE /W4 /WX)
    target_compile_options(accounts-c PRIVATE /W4 /WX)
else()
    target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
    target_compile_options(accounts-c PRIVATE -Wall -Wextra -Werror)
endif()
