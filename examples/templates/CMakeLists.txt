cmake_minimum_required(VERSION 3.25)
project(PolyGlueTemplates LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_executable(stamps-check stamps-check.cpp)
set_target_properties(stamps-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(stamps-check PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(stamps-check generated LANGUAGES cpp)
add_test(NAME stamps-check COMMAND stamps-check)
