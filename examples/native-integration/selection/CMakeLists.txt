cmake_minimum_required(VERSION 3.26)
project(PolyGlueSelection LANGUAGES C CXX)

# Every language of the module is included, and each target below takes the ones that fit it.
set(POLYGLUE_BUNDLES "" CACHE PATH "Directory of the generated bundles, one folder per language")

foreach(language c cpp java kotlin objc dart python csharp wasm)
    include("${POLYGLUE_BUNDLES}/${language}/polyglue-integration.cmake")
endforeach()

# Fails the configuration when a target got other languages than the expected ones.
function(expect_languages target)
    list(TRANSFORM ARGN PREPEND "tally-" OUTPUT_VARIABLE expected)
    get_target_property(attached ${target} POLYGLUE_ATTACHED_BUNDLES)

    if(NOT attached STREQUAL expected)
        message(FATAL_ERROR "${target} attached ${attached} instead of ${expected}")
    endif()
endfunction()

if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    add_executable(tally_native ../counter.cpp)
    target_link_options(tally_native PRIVATE --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPU8)
    set_target_properties(tally_native PROPERTIES SUFFIX ".mjs")
    set(languages c cpp wasm)
else()
    add_library(tally_native SHARED ../counter.cpp)

    if(CMAKE_SYSTEM_NAME MATCHES "^(iOS|tvOS|watchOS|visionOS)$")
        set(languages c cpp objc dart csharp)
    elseif(APPLE)
        set(languages c cpp java kotlin objc dart csharp)
    else()
        set(languages c cpp java kotlin dart csharp)
    endif()
endif()

set_target_properties(tally_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
polyglue_attach_tally(tally_native)
polyglue_attach_tally(tally_native)
expect_languages(tally_native ${languages})

# A static library of the C++ layer names its language, because a desktop target alone does not tell that it serves no other one.
add_library(tally-core STATIC ../counter.cpp)
set_target_properties(tally-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
polyglue_select_language(tally-core tally cpp)
expect_languages(tally-core cpp)

# A desktop build also makes the extension module that Python imports.
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|Windows)$")
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
    Python3_add_library(tally-python MODULE WITH_SOABI ../counter.cpp)
    set_target_properties(tally-python PROPERTIES OUTPUT_NAME tally_native LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/python$<0:>" CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    polyglue_attach_tally(tally-python)
    expect_languages(tally-python c cpp python)
endif()
