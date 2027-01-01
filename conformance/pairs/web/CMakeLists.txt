cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_web_pairs LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

file(GLOB C_HOST CONFIGURE_DEPENDS ../c/*.c)

# The app binary takes its default name from the module.
add_executable(pairs ${C_HOST} ../cpp/roster.cpp host-runner.cpp)
target_include_directories(pairs PRIVATE . ../cpp)

foreach(generated ../modules/units/generated ../modules/roads/generated ../modules/rails/generated ../generated)
    polyglue_add_module(pairs ${generated} LANGUAGES c cpp js)
endforeach()

# The binary goes in the native folder next to the support folder, where PolyGlue looks for it.
set_target_properties(pairs PROPERTIES SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../generated/native" C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(pairs PRIVATE -Wall -Wextra -Werror)
# Strict C11 hides the POSIX threads and the sleep that the C host uses.
target_compile_definitions(pairs PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
# C and C++ wait for JavaScript, so the export that runs their actions may suspend its stack.
target_link_options(pairs PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8 -sJSPI -sJSPI_EXPORTS=pairs_host_work)
