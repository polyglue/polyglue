cmake_minimum_required(VERSION 3.25)
project(PolyGlueBench LANGUAGES C CXX)

# The label names the build in the recorded baseline, so release and sanitizer numbers are never compared with each other.
set(POLYGLUE_BENCH_BUILD "release" CACHE STRING "Build label recorded with the baseline")

add_subdirectory(../../support support)

add_executable(bridge-bench bridge-bench.cpp)
set_target_properties(bridge-bench PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_definitions(bridge-bench PRIVATE POLYGLUE_BENCH_BUILD="${POLYGLUE_BENCH_BUILD}")
target_link_libraries(bridge-bench PRIVATE polyglue::runtime)
