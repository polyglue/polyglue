cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeStreams LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(readings-cpp readings-cpp.cpp readings-c.c)
set_target_properties(readings-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(readings-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(readings-cpp PRIVATE -Wall -Wextra -Werror)
find_package(Threads REQUIRED)
target_link_libraries(readings-cpp PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME readings-cpp COMMAND readings-cpp)
