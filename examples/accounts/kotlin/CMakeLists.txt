cmake_minimum_required(VERSION 3.25)
project(PolyGlueAccountsKotlin LANGUAGES C CXX)

include(../../generated/support/cmake/polyglue.cmake)

# The app binary the generated Kotlin loads: the C++ implementation and the JNI bridge of both modules.
add_library(samples SHARED ../cpp/accounts.cpp)
polyglue_add_module(samples ../domain/generated LANGUAGES cpp kotlin)
polyglue_add_module(samples ../repository/generated LANGUAGES cpp kotlin)
set_target_properties(samples PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(samples PRIVATE /W4 /WX)
else()
    target_compile_options(samples PRIVATE -Wall -Wextra -Werror)
endif()
