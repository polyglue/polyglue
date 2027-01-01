cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpClient LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)

# The C++ client as a library, which the C programs and the managed checks link next to the generated code of the module.
add_library(http-core STATIC cpp/http-client.cpp cpp/socket-loop-state.cpp)
set_target_properties(http-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_compile_options(http-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(http-core PUBLIC Threads::Threads)
polyglue_add_module(http-core generated LANGUAGES c)

# The C consumer reaches the C++ client only through the generated C functions. The live smoke reaches a public service, so it never runs in the routine tests, which only use the local fixture server.
foreach(program http-check http-live)
    add_executable(${program} c/${program}.c)
    set_target_properties(${program} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_compile_options(${program} PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(${program} PRIVATE http-core)
endforeach()

add_test(NAME http-check COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/run-check.py" "$<TARGET_FILE:http-check>")
