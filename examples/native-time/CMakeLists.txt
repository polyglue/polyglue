cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeTime LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(calendar-cpp calendar-cpp.cpp calendar-c.c)
set_target_properties(calendar-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(calendar-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(calendar-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(calendar-cpp PRIVATE polyglue::cpp)
add_test(NAME calendar-cpp COMMAND calendar-cpp)
