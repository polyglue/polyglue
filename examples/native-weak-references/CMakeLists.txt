cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeWeakReferences LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(hub-cpp hub-cpp.cpp)
set_target_properties(hub-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(hub-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(hub-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(hub-cpp PRIVATE PolyGlue::cpp)
add_test(NAME hub-cpp COMMAND hub-cpp)
