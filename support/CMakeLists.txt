cmake_minimum_required(VERSION 3.25)

add_library(polyglue-runtime STATIC
    core/src/abi.cpp
    core/src/async-abi.cpp
    core/src/async-operation.cpp
    core/src/async-runtime.cpp
    core/src/cancellation-abi.cpp
    core/src/cancellation-runtime.cpp
    core/src/error-details.cpp
    core/src/list-abi.cpp
    core/src/provider.cpp
    core/src/runtime.cpp
    core/src/status.cpp
    core/src/utf8.cpp
    core/src/value-abi.cpp
    core/src/value-buffer.cpp
    core/src/value-runtime.cpp
)
add_library(PolyGlue::runtime ALIAS polyglue-runtime)
target_include_directories(polyglue-runtime PUBLIC c/include)
target_compile_features(polyglue-runtime PUBLIC c_std_11 PRIVATE cxx_std_20)
set_target_properties(polyglue-runtime PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

add_library(polyglue-cpp INTERFACE)
add_library(PolyGlue::cpp ALIAS polyglue-cpp)
target_include_directories(polyglue-cpp INTERFACE cpp/include)
target_compile_features(polyglue-cpp INTERFACE cxx_std_20)
target_link_libraries(polyglue-cpp INTERFACE PolyGlue::runtime)
