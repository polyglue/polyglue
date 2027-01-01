cmake_minimum_required(VERSION 3.25)
project(PolyGlueJournal LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary holds the C++ code and the bridge of both modules. JavaScript and Dart Web share one WebAssembly build of it, and the same Dart library also runs natively.
if(EMSCRIPTEN)
    add_executable(journal journal.cpp)
    polyglue_add_module(journal ../atlas/generated LANGUAGES cpp js dart)
    polyglue_add_module(journal ../generated LANGUAGES cpp js dart)
    target_link_options(journal PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
    # The native folder next to the support folder holds the app binary with its Emscripten loader.
    set_target_properties(journal PROPERTIES SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../generated/native")
else()
    add_library(journal SHARED journal.cpp)
    polyglue_add_module(journal ../atlas/generated LANGUAGES cpp dart)
    polyglue_add_module(journal ../generated LANGUAGES cpp dart)
endif()

set_target_properties(journal PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
if(APPLE)
    set_target_properties(journal PROPERTIES FRAMEWORK TRUE MACOSX_FRAMEWORK_IDENTIFIER dev.polyglue.journal)
endif()

if(MSVC)
    target_compile_options(journal PRIVATE /W4 /WX)
else()
    target_compile_options(journal PRIVATE -Wall -Wextra -Werror)
endif()
