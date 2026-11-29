if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    message(FATAL_ERROR "The PolyGlue WASM adapter requires the Emscripten toolchain")
endif()

add_library(polyglue-wasm OBJECT "${CMAKE_CURRENT_LIST_DIR}/wasm-bridge.cpp" "${CMAKE_CURRENT_LIST_DIR}/wasm-provider.cpp")
add_library(PolyGlue::wasm ALIAS polyglue-wasm)
target_include_directories(polyglue-wasm PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(polyglue-wasm PUBLIC cxx_std_20)
target_link_libraries(polyglue-wasm PUBLIC PolyGlue::runtime)
