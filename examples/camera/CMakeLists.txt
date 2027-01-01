cmake_minimum_required(VERSION 3.25)
project(PolyGlueCamera LANGUAGES C CXX)

enable_testing()
include(../generated/support/cmake/polyglue.cmake)

# The C++ provider as a library, which the C fixtures and the managed checks link next to the generated code of the module.
add_library(camera-core STATIC cpp/image-processor.cpp)
set_target_properties(camera-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(camera-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(camera-core generated LANGUAGES c)

# The C fixtures reach the C++ provider only through the generated C functions.
add_executable(camera-check c/camera-check.c)
set_target_properties(camera-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(camera-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(camera-check PRIVATE camera-core)
add_test(NAME camera-check COMMAND camera-check)
