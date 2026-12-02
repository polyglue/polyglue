cmake_minimum_required(VERSION 3.25)

option(POLYGLUE_SHARED "Build the PolyGlue runtime as a shared library" OFF)

if(POLYGLUE_SHARED)
    set(POLYGLUE_RUNTIME_TYPE SHARED)
else()
    set(POLYGLUE_RUNTIME_TYPE STATIC)
endif()

add_library(polyglue-runtime ${POLYGLUE_RUNTIME_TYPE}
    core/src/abi.cpp
    core/src/async-abi.cpp
    core/src/async-operation.cpp
    core/src/async-runtime.cpp
    core/src/cancellation-abi.cpp
    core/src/cancellation-runtime.cpp
    core/src/data-runtime.cpp
    core/src/error-details.cpp
    core/src/list-abi.cpp
    core/src/provider.cpp
    core/src/runtime.cpp
    core/src/service-abi.cpp
    core/src/service-runtime.cpp
    core/src/service-declarations.cpp
    core/src/service-slots.cpp
    core/src/status.cpp
    core/src/stream-runtime.cpp
    core/src/utf8.cpp
    core/src/value-abi.cpp
    core/src/value-buffer.cpp
    core/src/value-runtime.cpp
)
add_library(polyglue::runtime ALIAS polyglue-runtime)
target_include_directories(polyglue-runtime PUBLIC c/include PRIVATE cpp/include)
target_compile_features(polyglue-runtime PUBLIC c_std_11 PRIVATE cxx_std_20)
set_target_properties(polyglue-runtime PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
target_compile_definitions(polyglue-runtime PRIVATE POLYGLUE_BUILDING_RUNTIME)

if(POLYGLUE_SHARED)
    target_compile_definitions(polyglue-runtime PUBLIC POLYGLUE_SHARED)
endif()

add_library(polyglue-cpp INTERFACE)
add_library(polyglue::cpp ALIAS polyglue-cpp)
target_include_directories(polyglue-cpp INTERFACE cpp/include)
target_compile_features(polyglue-cpp INTERFACE cxx_std_20)
target_link_libraries(polyglue-cpp INTERFACE polyglue::runtime)
