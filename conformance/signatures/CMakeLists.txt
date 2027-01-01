cmake_minimum_required(VERSION 3.25)
project(PolyGlueSignatures LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

# The C++ survey provider and its generated bridge, which every check of a call order links.
add_library(atlas-core STATIC cpp/survey.cpp)
set_target_properties(atlas-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(atlas-core PUBLIC cpp)
target_compile_options(atlas-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(atlas-core generated LANGUAGES c)

add_executable(signatures-check-c c/signatures-check.c)
set_target_properties(signatures-check-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON LINKER_LANGUAGE CXX)
target_compile_options(signatures-check-c PRIVATE -Wall -Wextra -Werror)
target_link_libraries(signatures-check-c PRIVATE atlas-core)
add_test(NAME signatures-check-c COMMAND signatures-check-c)
