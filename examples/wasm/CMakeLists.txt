cmake_minimum_required(VERSION 3.25)
project(PolyGlueWasmFixture LANGUAGES C CXX)

add_subdirectory("${POLYGLUE_WASM_BUNDLE}/support" support)
include("${POLYGLUE_WASM_BUNDLE}/support/wasm/wasm-target.cmake")

add_executable(arithmetic-wasm arithmetic-fixture.cpp ../native/arithmetic-providers.cpp "${POLYGLUE_WASM_BUNDLE}/polyglue-wasm.cpp")
target_include_directories(arithmetic-wasm PRIVATE "${POLYGLUE_WASM_BUNDLE}" ../native)
target_link_libraries(arithmetic-wasm PRIVATE PolyGlue::wasm)
target_compile_options(arithmetic-wasm PRIVATE -Wall -Wextra -Werror)
target_link_options(arithmetic-wasm PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
set_target_properties(arithmetic-wasm PROPERTIES SUFFIX ".mjs" CXX_EXTENSIONS OFF)
