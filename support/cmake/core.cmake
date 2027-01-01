# The PolyGlue runtime, which every language of an app shares, in the mode polyglue_add_support chose: embedded, shared or borrowed.
if(mode STREQUAL "shared")
    set(POLYGLUE_RUNTIME_TYPE SHARED)
else()
    set(POLYGLUE_RUNTIME_TYPE STATIC)
endif()

set(POLYGLUE_CORE_SOURCES
    "${polyglueSupportRoot}/core/src/abi.cpp"
    "${polyglueSupportRoot}/core/src/async-abi.cpp"
    "${polyglueSupportRoot}/core/src/async-operation.cpp"
    "${polyglueSupportRoot}/core/src/async-runtime.cpp"
    "${polyglueSupportRoot}/core/src/bootstrap.cpp"
    "${polyglueSupportRoot}/core/src/core-exports.cpp"
    "${polyglueSupportRoot}/core/src/data-runtime.cpp"
    "${polyglueSupportRoot}/core/src/error-details.cpp"
    "${polyglueSupportRoot}/core/src/library-lease.cpp"
    "${polyglueSupportRoot}/core/src/provider.cpp"
    "${polyglueSupportRoot}/core/src/runtime.cpp"
    "${polyglueSupportRoot}/core/src/service-abi.cpp"
    "${polyglueSupportRoot}/core/src/service-runtime.cpp"
    "${polyglueSupportRoot}/core/src/service-declarations.cpp"
    "${polyglueSupportRoot}/core/src/service-slots.cpp"
    "${polyglueSupportRoot}/core/src/status.cpp"
    "${polyglueSupportRoot}/core/src/stream-runtime.cpp"
    "${polyglueSupportRoot}/core/src/typed-values.cpp"
    "${polyglueSupportRoot}/core/src/utf8.cpp"
    "${polyglueSupportRoot}/core/src/value-abi.cpp"
    "${polyglueSupportRoot}/core/src/value-buffer.cpp"
    "${polyglueSupportRoot}/core/src/value-runtime.cpp"
)

# Builds one core: the static or shared runtime, or in the borrowed mode the static owner that an image of the same build can hand to borrowed libraries.
function(polyglue_add_core target type)
    add_library(${target} ${type} ${POLYGLUE_CORE_SOURCES})
    target_include_directories(${target} PUBLIC "${polyglueSupportRoot}/c/include" PRIVATE "${polyglueSupportRoot}/cpp/include")
    target_compile_features(${target} PUBLIC c_std_11 PRIVATE cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_definitions(${target} PRIVATE POLYGLUE_BUILDING_RUNTIME)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
endfunction()

# The borrowed mode makes polyglue-runtime the forwarders to the table of the core that owns the process, so every component links it unchanged and the image has no core.
if(mode STREQUAL "borrowed")
    add_library(polyglue-runtime STATIC "${polyglueSupportRoot}/core/borrowed/borrowed-core.cpp")
    target_include_directories(polyglue-runtime PUBLIC "${polyglueSupportRoot}/c/include")
    target_compile_features(polyglue-runtime PUBLIC c_std_11 PRIVATE cxx_std_20)
    set_target_properties(polyglue-runtime PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON POLYGLUE_CORE_MODE borrowed)
    polyglue_add_core(polyglue-owner STATIC)
    add_library(polyglue::owner ALIAS polyglue-owner)
else()
    polyglue_add_core(polyglue-runtime ${POLYGLUE_RUNTIME_TYPE})

    if(mode STREQUAL "shared")
        set_target_properties(polyglue-runtime PROPERTIES POLYGLUE_CORE_MODE shared)
    else()
        set_target_properties(polyglue-runtime PROPERTIES POLYGLUE_CORE_MODE embedded)
    endif()
endif()

add_library(polyglue::runtime ALIAS polyglue-runtime)

if(mode STREQUAL "shared")
    target_compile_definitions(polyglue-runtime PUBLIC POLYGLUE_SHARED)
endif()

add_library(polyglue-cpp INTERFACE)
add_library(polyglue::cpp ALIAS polyglue-cpp)
target_include_directories(polyglue-cpp INTERFACE "${polyglueSupportRoot}/cpp/include")
target_compile_features(polyglue-cpp INTERFACE cxx_std_20)
target_link_libraries(polyglue-cpp INTERFACE polyglue::runtime)
