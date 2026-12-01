cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeNested LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(scores-cpp scores-cpp.cpp)
set_target_properties(scores-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(scores-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(scores-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(scores-cpp PRIVATE polyglue::cpp)
add_test(NAME scores-cpp COMMAND scores-cpp)
