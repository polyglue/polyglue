cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeEquality LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(shapes-module STATIC)
target_compile_options(shapes-module PRIVATE -Wall -Wextra -Werror)
set(shapesLanguages cpp)

# The Swift sample also needs the C API of the module.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/c/internal")
    list(APPEND shapesLanguages c)
endif()

polyglue_add_module(shapes-module generated LANGUAGES ${shapesLanguages})

add_executable(equality-cpp equality-cpp.cpp)
set_target_properties(equality-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(equality-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(equality-cpp PRIVATE shapes-module)
add_test(NAME equality-cpp COMMAND equality-cpp)
