cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsWasm LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# Both modules share one WebAssembly instance, so the C++ implementation and the bridge of both link into the one app binary.
add_executable(accounts-wasm ../cpp/accounts.cpp)
polyglue_add_module(accounts-wasm ../domain/generated LANGUAGES cpp js)
polyglue_add_module(accounts-wasm ../repository/generated LANGUAGES cpp js)
target_include_directories(accounts-wasm PRIVATE ../cpp)
target_compile_options(accounts-wasm PRIVATE -Wall -Wextra -Werror)
target_link_options(accounts-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
# PolyGlue.load finds the app binary with its Emscripten loader in the native folder next to the support folder.
set_target_properties(accounts-wasm PROPERTIES OUTPUT_NAME samples SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../../generated/native" CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
