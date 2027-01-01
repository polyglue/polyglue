# The functions of the runtime under the names that Dart, C# and WebAssembly find them by.
add_library(polyglue-wire OBJECT "${polyglueSupportRoot}/wire/wire-functions.cpp")
add_library(polyglue::wire ALIAS polyglue-wire)
target_compile_features(polyglue-wire PUBLIC cxx_std_20)
target_link_libraries(polyglue-wire PUBLIC polyglue::cpp)
set_target_properties(polyglue-wire PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
