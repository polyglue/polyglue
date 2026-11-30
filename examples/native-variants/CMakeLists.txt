cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeVariants LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(responses-cpp responses-cpp.cpp)
set_target_properties(responses-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(responses-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(responses-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(responses-cpp PRIVATE PolyGlue::cpp)
add_test(NAME responses-cpp COMMAND responses-cpp)
