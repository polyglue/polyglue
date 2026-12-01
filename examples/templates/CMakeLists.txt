cmake_minimum_required(VERSION 3.25)
project(PolyGlueTemplates LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(stamps-check stamps-check.cpp)
set_target_properties(stamps-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(stamps-check PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(stamps-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(stamps-check PRIVATE PolyGlue::cpp)
add_test(NAME stamps-check COMMAND stamps-check)
