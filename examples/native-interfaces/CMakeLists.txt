cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeInterfaces LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(greetings-cpp greetings-cpp.cpp greetings-c.c)
set_target_properties(greetings-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
set_target_properties(greetings-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(greetings-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(greetings-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(greetings-cpp PRIVATE polyglue::cpp)
add_test(NAME greetings-cpp COMMAND greetings-cpp)
