cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpBlocking LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The blocking C++ client, which every host links next to its own generated bindings.
add_library(blocking-core STATIC cpp/blocking-http-client.cpp)
set_target_properties(blocking-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(blocking-core PUBLIC cpp)
polyglue_add_module(blocking-core generated LANGUAGES c)

if(WIN32)
    target_link_libraries(blocking-core PUBLIC ws2_32)
endif()

if(MSVC)
    target_compile_options(blocking-core PRIVATE /W4 /WX)
else()
    target_compile_options(blocking-core PRIVATE -Wall -Wextra -Werror)
endif()

# The C and C++ worker checks. The fixture server's port is their only argument.
if(NOT WIN32)
    add_executable(blocking-c-check c/worker-check.c)
    set_target_properties(blocking-c-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF LINKER_LANGUAGE CXX)
    target_compile_options(blocking-c-check PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(blocking-c-check PRIVATE blocking-core)

    add_executable(blocking-cpp-check cpp/worker-check.cpp)
    set_target_properties(blocking-cpp-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(blocking-cpp-check PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(blocking-cpp-check PRIVATE blocking-core)
endif()
