cmake_minimum_required(VERSION 3.25)
project(PolyGlueAsyncStatics LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

add_library(weather-station STATIC gauge.c units.c weather.cpp)
set_target_properties(weather-station PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(weather-station PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(weather-station generated LANGUAGES c)

add_executable(weather-check-cpp weather-check-cpp.cpp)
set_target_properties(weather-check-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(weather-check-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(weather-check-cpp PRIVATE weather-station)
add_test(NAME weather-check-cpp COMMAND weather-check-cpp)
set_tests_properties(weather-check-cpp PROPERTIES TIMEOUT 10)

add_executable(weather-check-c weather-check-c.c)
set_target_properties(weather-check-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF LINKER_LANGUAGE CXX)
target_compile_options(weather-check-c PRIVATE -Wall -Wextra -Werror)
target_link_libraries(weather-check-c PRIVATE weather-station)
add_test(NAME weather-check-c COMMAND weather-check-c)
set_tests_properties(weather-check-c PROPERTIES TIMEOUT 10)
