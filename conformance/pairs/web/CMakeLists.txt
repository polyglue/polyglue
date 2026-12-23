cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_web_pairs LANGUAGES C CXX)

set(POLYGLUE_BUNDLES "" CACHE PATH "Directory of the generated bundles, one per target and module, such as wasm-pairs")

file(GLOB C_HOST CONFIGURE_DEPENDS ../c/*.c)

# The app binary takes its default name from the module.
add_executable(pairs_native ${C_HOST} ../cpp/roster.cpp host-runner.cpp "${POLYGLUE_BUNDLES}/cpp-pairs/pairs.cpp")
target_include_directories(pairs_native PRIVATE . ../cpp "${POLYGLUE_BUNDLES}/cpp-pairs")

foreach(module units roads rails pairs)
    include("${POLYGLUE_BUNDLES}/wasm-${module}/polyglue-integration.cmake")
    cmake_language(CALL polyglue_attach_${module} pairs_native)
endforeach()

foreach(module units roads rails)
    target_include_directories(pairs_native PRIVATE "${POLYGLUE_BUNDLES}/cpp-${module}/include")
endforeach()

set_target_properties(pairs_native PROPERTIES SUFFIX ".mjs" C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(pairs_native PRIVATE -Wall -Wextra -Werror)
# Strict C11 hides the POSIX threads and the sleep that the C host uses.
target_compile_definitions(pairs_native PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
# C and C++ wait for JavaScript, so the export that runs their actions may suspend its stack.
target_link_options(pairs_native PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sJSPI -sJSPI_EXPORTS=pairs_host_work)
