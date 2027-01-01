cmake_minimum_required(VERSION 3.25)
project(polyglue_desugaring LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

add_library(schedule SHARED ../../schedule/cpp/planner.cpp)
polyglue_add_module(schedule ../../schedule/generated LANGUAGES cpp kotlin)
# The library brings the Kotlin classes of booking and the app the Java ones. The one app binary holds the bridge of both.
polyglue_add_module(schedule ../../booking/generated LANGUAGES cpp java kotlin)
target_compile_options(schedule PRIVATE -Wall -Wextra -Werror)
