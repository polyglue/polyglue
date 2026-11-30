cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeStreamValues LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(feed-cpp feed-cpp.cpp)
set_target_properties(feed-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(feed-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(feed-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(feed-cpp PRIVATE PolyGlue::cpp)
add_test(NAME feed-cpp COMMAND feed-cpp)
