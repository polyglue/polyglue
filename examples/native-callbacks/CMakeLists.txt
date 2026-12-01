cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeCallbacks LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(progress-cpp progress-cpp.cpp)
set_target_properties(progress-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(progress-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(progress-cpp PRIVATE -Wall -Wextra -Werror)
find_package(Threads REQUIRED)
target_link_libraries(progress-cpp PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME progress-cpp COMMAND progress-cpp)
