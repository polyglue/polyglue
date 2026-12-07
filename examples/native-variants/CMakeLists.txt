cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeVariants LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(responses-cpp responses-cpp.cpp responses-c.c)
set_target_properties(responses-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(responses-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(responses-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(responses-cpp PRIVATE polyglue::cpp)
add_test(NAME responses-cpp COMMAND responses-cpp)
