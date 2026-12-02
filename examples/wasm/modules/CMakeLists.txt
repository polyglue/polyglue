cmake_minimum_required(VERSION 3.25)
project(PolyGlueWasmModules LANGUAGES C CXX)

# Both modules share one WebAssembly instance, so the support library comes from one bundle and both glues link into one executable.
add_subdirectory("${POLYGLUE_DOMAIN_WASM}/support" support)
include("${POLYGLUE_DOMAIN_WASM}/support/wasm/wasm-target.cmake")

add_executable(accounts-wasm accounts/accounts.cpp "${POLYGLUE_ACCOUNTS_CPP}/include/app/accounts/accounts.cpp" "${POLYGLUE_DOMAIN_WASM}/domain-wasm.cpp" "${POLYGLUE_ACCOUNTS_WASM}/accounts-wasm.cpp")
target_include_directories(accounts-wasm PRIVATE "${POLYGLUE_DOMAIN_WASM}/include" "${POLYGLUE_ACCOUNTS_WASM}/include" "${POLYGLUE_DOMAIN_CPP}/include" "${POLYGLUE_ACCOUNTS_CPP}/include" accounts)
target_link_libraries(accounts-wasm PRIVATE polyglue::wasm)
target_compile_options(accounts-wasm PRIVATE -Wall -Wextra -Werror)
target_link_options(accounts-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
set_target_properties(accounts-wasm PROPERTIES OUTPUT_NAME accounts_native SUFFIX ".mjs" CXX_EXTENSIONS OFF)
