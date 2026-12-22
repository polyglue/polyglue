cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsObjc LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_DOMAIN_OBJC_BUNDLE "" CACHE PATH "Directory containing the generated Objective-C bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")
set(POLYGLUE_REPOSITORY_OBJC_BUNDLE "" CACHE PATH "Directory containing the generated Objective-C bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_DOMAIN_OBJC_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_OBJC_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_DOMAIN_OBJC_BUNDLE, POLYGLUE_REPOSITORY_CPP_BUNDLE and POLYGLUE_REPOSITORY_OBJC_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_REPOSITORY_OBJC_BUNDLE}/support" support)
include("${POLYGLUE_REPOSITORY_OBJC_BUNDLE}/support/objc/objc-target.cmake")

# Each module's Objective-C bindings compile on their own, and the repository reaches the domain's headers through its module and its C header prefix.
file(GLOB domain_sources CONFIGURE_DEPENDS "${POLYGLUE_DOMAIN_OBJC_BUNDLE}/objc/*.mm")
add_library(domain-objc STATIC ${domain_sources})
target_include_directories(domain-objc PUBLIC "${POLYGLUE_DOMAIN_OBJC_BUNDLE}/objc" "${POLYGLUE_DOMAIN_OBJC_BUNDLE}/include")
target_link_libraries(domain-objc PUBLIC polyglue::objc)

file(GLOB repository_sources CONFIGURE_DEPENDS "${POLYGLUE_REPOSITORY_OBJC_BUNDLE}/objc/*.mm")
add_library(repository-objc STATIC ${repository_sources})
target_include_directories(repository-objc PUBLIC "${POLYGLUE_REPOSITORY_OBJC_BUNDLE}/objc")
target_link_libraries(repository-objc PUBLIC domain-objc)

foreach(bindings domain-objc repository-objc)
    target_compile_options(${bindings} PRIVATE -fobjc-arc -Wall -Wextra -Werror)
    set_target_properties(${bindings} PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
endforeach()

# The C++ implementation and the C ABI of the repository module, which the Objective-C bindings call.
add_library(accounts-core STATIC ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp")
set_target_properties(accounts-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(accounts-core PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" ../cpp)
target_compile_options(accounts-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(accounts-core PUBLIC polyglue::cpp)

add_executable(accounts-check accounts-check.m)
target_compile_options(accounts-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(accounts-check PRIVATE repository-objc accounts-core)
add_test(NAME accounts-check COMMAND accounts-check)
