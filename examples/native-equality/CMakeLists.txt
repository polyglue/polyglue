cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeEquality LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(equality-cpp equality-cpp.cpp)
set_target_properties(equality-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(equality-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(equality-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(equality-cpp PRIVATE polyglue::cpp)
add_test(NAME equality-cpp COMMAND equality-cpp)
