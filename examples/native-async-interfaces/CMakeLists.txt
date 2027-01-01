cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeAsyncInterfaces LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(crew-module STATIC)
target_compile_options(crew-module PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(crew-module generated LANGUAGES cpp)

add_executable(crew-cpp crew-cpp.cpp)
set_target_properties(crew-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(crew-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(crew-cpp PRIVATE crew-module)
add_test(NAME crew-cpp COMMAND crew-cpp)
