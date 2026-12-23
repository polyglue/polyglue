cmake_minimum_required(VERSION 3.25)
project(PolyGlueWasmModules LANGUAGES C CXX)

# Both modules share one WebAssembly instance, so the support library comes from one bundle and both glues link into one executable.
set(domain "${CMAKE_CURRENT_SOURCE_DIR}/domain/generated")
set(accounts "${CMAKE_CURRENT_SOURCE_DIR}/accounts/generated")
add_subdirectory("${domain}/wasm/support" support)
include("${domain}/wasm/support/wasm/wasm-target.cmake")

add_executable(accounts-wasm accounts/accounts.cpp "${accounts}/cpp/include/app/accounts/accounts.cpp" "${domain}/wasm/domain-wasm.cpp" "${accounts}/wasm/accounts-wasm.cpp")
target_include_directories(accounts-wasm PRIVATE "${domain}/wasm/include" "${accounts}/wasm/include" "${domain}/cpp/include" "${accounts}/cpp/include" accounts)
target_link_libraries(accounts-wasm PRIVATE polyglue::wasm)
target_compile_options(accounts-wasm PRIVATE -Wall -Wextra -Werror)
target_link_options(accounts-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
set_target_properties(accounts-wasm PROPERTIES OUTPUT_NAME accounts_native SUFFIX ".mjs" CXX_EXTENSIONS OFF)
