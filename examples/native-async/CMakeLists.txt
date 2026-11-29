cmake_minimum_required(VERSION 3.25)
project(PolyGlueAsyncExample LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(sensor-c sensor-c.c)
set_target_properties(sensor-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(sensor-c PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_link_libraries(sensor-c PRIVATE PolyGlue::runtime)
add_test(NAME sensor-c COMMAND sensor-c)
set_tests_properties(sensor-c PROPERTIES TIMEOUT 10)
