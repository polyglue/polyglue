cmake_minimum_required(VERSION 3.25)
project(PolyGlueCamera LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing the generated C++ bindings of the camera module")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

# The C fixtures and the C++ grayscale provider link into one program. They meet only through the generated C ABI.
add_executable(camera-check c/camera-check.c cpp/image-processor.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(camera-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(camera-check PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(camera-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(camera-check PRIVATE polyglue::cpp)
add_test(NAME camera-check COMMAND camera-check)

# The same C++ provider as a library, so the managed checks link it next to their generated bindings.
add_library(camera-core STATIC cpp/image-processor.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(camera-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(camera-core PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)
target_compile_options(camera-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(camera-core PUBLIC polyglue::cpp)
