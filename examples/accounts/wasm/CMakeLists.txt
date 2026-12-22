cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsWasm LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of domain")
set(POLYGLUE_DOMAIN_WASM_BUNDLE "" CACHE PATH "Directory containing the generated WASM bindings of domain")
set(POLYGLUE_REPOSITORY_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of repository")
set(POLYGLUE_REPOSITORY_WASM_BUNDLE "" CACHE PATH "Directory containing the generated WASM bindings of repository")

if(NOT POLYGLUE_DOMAIN_CPP_BUNDLE OR NOT POLYGLUE_DOMAIN_WASM_BUNDLE OR NOT POLYGLUE_REPOSITORY_CPP_BUNDLE OR NOT POLYGLUE_REPOSITORY_WASM_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_DOMAIN_CPP_BUNDLE, POLYGLUE_DOMAIN_WASM_BUNDLE, POLYGLUE_REPOSITORY_CPP_BUNDLE and POLYGLUE_REPOSITORY_WASM_BUNDLE to the generated bundles")
endif()

# Both modules share one WebAssembly instance, so the support library comes from one bundle and both glues link into the one app binary.
add_subdirectory("${POLYGLUE_DOMAIN_WASM_BUNDLE}/support" support)
include("${POLYGLUE_DOMAIN_WASM_BUNDLE}/support/wasm/wasm-target.cmake")

add_executable(accounts-wasm ../cpp/accounts.cpp "${POLYGLUE_REPOSITORY_CPP_BUNDLE}/repository.cpp" "${POLYGLUE_DOMAIN_WASM_BUNDLE}/domain-wasm.cpp" "${POLYGLUE_REPOSITORY_WASM_BUNDLE}/repository-wasm.cpp")
target_include_directories(accounts-wasm PRIVATE "${POLYGLUE_DOMAIN_CPP_BUNDLE}/include" "${POLYGLUE_REPOSITORY_CPP_BUNDLE}" "${POLYGLUE_DOMAIN_WASM_BUNDLE}/include" "${POLYGLUE_REPOSITORY_WASM_BUNDLE}/include" ../cpp)
target_link_libraries(accounts-wasm PRIVATE polyglue::wasm)
target_compile_options(accounts-wasm PRIVATE -Wall -Wextra -Werror)
target_link_options(accounts-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
set_target_properties(accounts-wasm PROPERTIES OUTPUT_NAME accounts_native SUFFIX ".mjs" CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
