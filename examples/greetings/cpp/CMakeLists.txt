cmake_minimum_required(VERSION 3.25)
project(PolyGlueGreetings LANGUAGES C CXX)

enable_testing()
include(../generated/support/cmake/polyglue.cmake)

add_library(greetings-core STATIC greeter.cpp)
set_target_properties(greetings-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(greetings-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(greetings-core ../generated LANGUAGES cpp)

add_executable(greetings-check greetings-check.cpp)
set_target_properties(greetings-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(greetings-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(greetings-check PRIVATE greetings-core)
add_test(NAME greetings-check COMMAND greetings-check)
