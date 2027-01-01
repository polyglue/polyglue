if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    message(FATAL_ERROR "The PolyGlue WASM adapter requires the Emscripten toolchain")
endif()

add_library(polyglue-wasm OBJECT "${polyglueSupportRoot}/wasm/wasm-host.cpp")
add_library(polyglue::wasm ALIAS polyglue-wasm)
target_include_directories(polyglue-wasm PUBLIC "${polyglueSupportRoot}/wasm/include")
target_compile_features(polyglue-wasm PUBLIC cxx_std_20)
target_compile_options(polyglue-runtime PRIVATE -fwasm-exceptions)
target_compile_options(polyglue-wire PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fwasm-exceptions>)
target_compile_options(polyglue-wasm PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-fwasm-exceptions>)
# A value nests up to 256 levels, which the default stack of 64 KiB does not hold.
target_link_options(polyglue-wasm INTERFACE -fwasm-exceptions -sSTACK_SIZE=1048576)
target_link_libraries(polyglue-wasm PUBLIC polyglue::cpp)
