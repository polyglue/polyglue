find_package(Threads REQUIRED)

add_library(polyglue-dart OBJECT "${CMAKE_CURRENT_LIST_DIR}/dart-bridge.cpp")
add_library(polyglue::dart ALIAS polyglue-dart)
target_include_directories(polyglue-dart PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(polyglue-dart PUBLIC cxx_std_20)
target_link_libraries(polyglue-dart PUBLIC polyglue::cpp Threads::Threads)
set_target_properties(polyglue-dart PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
