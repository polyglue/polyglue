cmake_minimum_required(VERSION 3.25)

option(POLYGLUE_SHARED "Build the PolyGlue runtime as a shared library" OFF)
option(POLYGLUE_BORROWED "Build polyglue-runtime as forwarders to the core that owns the process" OFF)

if(POLYGLUE_SHARED)
    set(POLYGLUE_RUNTIME_TYPE SHARED)
else()
    set(POLYGLUE_RUNTIME_TYPE STATIC)
endif()

set(POLYGLUE_CORE_SOURCES
    core/src/abi.cpp
    core/src/async-abi.cpp
    core/src/async-operation.cpp
    core/src/async-runtime.cpp
    core/src/bootstrap.cpp
    core/src/cancellation-abi.cpp
    core/src/cancellation-runtime.cpp
    core/src/core-exports.cpp
    core/src/data-runtime.cpp
    core/src/error-details.cpp
    core/src/library-lease.cpp
    core/src/list-abi.cpp
    core/src/provider.cpp
    core/src/runtime.cpp
    core/src/service-abi.cpp
    core/src/service-runtime.cpp
    core/src/service-declarations.cpp
    core/src/service-slots.cpp
    core/src/status.cpp
    core/src/stream-runtime.cpp
    core/src/transfer-runtime.cpp
    core/src/utf8.cpp
    core/src/value-abi.cpp
    core/src/value-buffer.cpp
    core/src/value-runtime.cpp
)

# Builds one core: the static or shared runtime, or in the borrowed mode the static owner that an image of the same build can hand to borrowed libraries.
function(polyglue_add_core target type)
    add_library(${target} ${type} ${POLYGLUE_CORE_SOURCES})
    target_include_directories(${target} PUBLIC c/include PRIVATE cpp/include)
    target_compile_features(${target} PUBLIC c_std_11 PRIVATE cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_definitions(${target} PRIVATE POLYGLUE_BUILDING_RUNTIME)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
endfunction()

# The borrowed mode makes polyglue-runtime the forwarders to the table of the core that owns the process, so every component links it unchanged and the image has no core.
if(POLYGLUE_BORROWED)
    add_library(polyglue-runtime STATIC core/borrowed/borrowed-core.cpp)
    target_include_directories(polyglue-runtime PUBLIC c/include)
    target_compile_features(polyglue-runtime PUBLIC c_std_11 PRIVATE cxx_std_20)
    set_target_properties(polyglue-runtime PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON POLYGLUE_CORE_MODE borrowed)
    polyglue_add_core(polyglue-owner STATIC)
    add_library(polyglue::owner ALIAS polyglue-owner)
else()
    polyglue_add_core(polyglue-runtime ${POLYGLUE_RUNTIME_TYPE})

    if(POLYGLUE_SHARED)
        set_target_properties(polyglue-runtime PROPERTIES POLYGLUE_CORE_MODE shared)
    else()
        set_target_properties(polyglue-runtime PROPERTIES POLYGLUE_CORE_MODE embedded)
    endif()
endif()

add_library(polyglue::runtime ALIAS polyglue-runtime)

if(POLYGLUE_SHARED)
    target_compile_definitions(polyglue-runtime PUBLIC POLYGLUE_SHARED)
endif()

add_library(polyglue-cpp INTERFACE)
add_library(polyglue::cpp ALIAS polyglue-cpp)
target_include_directories(polyglue-cpp INTERFACE cpp/include)
target_compile_features(polyglue-cpp INTERFACE cxx_std_20)
target_link_libraries(polyglue-cpp INTERFACE polyglue::runtime)
