cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeValues LANGUAGES C CXX)

enable_testing()
option(POLYGLUE_CPP_SAMPLE "Build the C++ value fixture" OFF)
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_library(values-fixture STATIC values-fixture.c)
set_target_properties(values-fixture PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(values-fixture PUBLIC "${POLYGLUE_GENERATED_DIR}")
target_link_libraries(values-fixture PUBLIC polyglue::runtime)

add_executable(values-c values-c.c)
set_target_properties(values-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(values-c PRIVATE values-fixture)
add_test(NAME values-c COMMAND values-c)

if(POLYGLUE_CPP_SAMPLE)
    add_executable(values-cpp values-cpp.cpp values-handover.c values-interop.cpp)
    set_target_properties(values-cpp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(values-cpp PRIVATE values-fixture polyglue::cpp)
    add_test(NAME values-cpp COMMAND values-cpp)
endif()
