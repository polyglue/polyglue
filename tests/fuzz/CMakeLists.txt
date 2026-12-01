cmake_minimum_required(VERSION 3.25)
project(PolyGlueFuzz LANGUAGES C CXX)

# With POLYGLUE_LIBFUZZER the targets link libFuzzer, which needs Clang with its fuzzer runtime. Otherwise each target links a replay driver that runs saved inputs and a seeded random sweep, so every toolchain builds and exercises the same entry points.
option(POLYGLUE_LIBFUZZER "Link the targets with libFuzzer" OFF)

add_subdirectory(../../support support)

set(POLYGLUE_FUZZ_TARGETS utf8-values byte-values scalar-arrays value-lists packed-lists record-list-words uuid-text status-codes async-bindings)

foreach(target IN LISTS POLYGLUE_FUZZ_TARGETS)
    add_executable(fuzz-${target} ${target}.cpp)
    set_target_properties(fuzz-${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(fuzz-${target} PRIVATE polyglue::cpp)

    if(POLYGLUE_LIBFUZZER)
        target_link_options(fuzz-${target} PRIVATE -fsanitize=fuzzer)
    else()
        target_sources(fuzz-${target} PRIVATE replay-driver.cpp)
    endif()
endforeach()
