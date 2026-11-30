cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeRegistry LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(registry-cpp registry-cpp.cpp)
set_target_properties(registry-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(registry-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(registry-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(registry-cpp PRIVATE PolyGlue::cpp)
add_test(NAME registry-cpp COMMAND registry-cpp)
