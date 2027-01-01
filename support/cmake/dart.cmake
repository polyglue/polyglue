find_package(Threads REQUIRED)

add_library(polyglue-dart OBJECT
    "${polyglueSupportRoot}/dart/src/attachment-abi.cpp"
    "${polyglueSupportRoot}/dart/src/call-abi.cpp"
    "${polyglueSupportRoot}/dart/src/stream-abi.cpp"
)
add_library(polyglue::dart ALIAS polyglue-dart)
target_include_directories(polyglue-dart PUBLIC "${polyglueSupportRoot}/dart/include")
target_compile_features(polyglue-dart PUBLIC cxx_std_20)
target_link_libraries(polyglue-dart PUBLIC polyglue::cpp Threads::Threads)
set_target_properties(polyglue-dart PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
