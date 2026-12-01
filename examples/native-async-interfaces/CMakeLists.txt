cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeAsyncInterfaces LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(crew-cpp crew-cpp.cpp)
set_target_properties(crew-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(crew-cpp PRIVATE "${POLYGLUE_GENERATED_DIR}")
target_compile_options(crew-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(crew-cpp PRIVATE PolyGlue::cpp)
add_test(NAME crew-cpp COMMAND crew-cpp)
