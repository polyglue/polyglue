cmake_minimum_required(VERSION 3.25)
project(polyglue_oldest_android LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

add_library(oldest_android SHARED src/main/cpp/trip.cpp)
polyglue_add_module(oldest_android generated LANGUAGES cpp kotlin)
target_compile_options(oldest_android PRIVATE -Wall -Wextra -Werror)
