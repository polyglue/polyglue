cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeRecordLists LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(shapes-cpp shapes-cpp.cpp)
set_target_properties(shapes-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(shapes-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(shapes-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(shapes-cpp PRIVATE PolyGlue::cpp)
add_test(NAME shapes-cpp COMMAND shapes-cpp)
