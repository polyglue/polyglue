cmake_minimum_required(VERSION 3.25)
project(PolyGlueCoreModes LANGUAGES C CXX)

# Two shared libraries in one process attach the support with the same core mode. Embedded gives each its own core, shared gives both one core, and borrowed gives neither a core: both route every call through the table of the core the program owns.
enable_testing()
set(POLYGLUE_TEST_CORE_MODE "embedded" CACHE STRING "Core mode of both libraries")
include("${CMAKE_CURRENT_LIST_DIR}/../../../support/cmake/support-lib.cmake")

foreach(plugin IN ITEMS first second)
    add_library(core-mode-${plugin} SHARED ${plugin}-plugin.c)
    set_target_properties(core-mode-${plugin} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF C_VISIBILITY_PRESET hidden POLYGLUE_CORE_MODE "${POLYGLUE_TEST_CORE_MODE}")
    polyglue_attach_support(core-mode-${plugin} COMPONENTS c)
endforeach()

add_executable(core-modes core-modes.c)
set_target_properties(core-modes PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(core-modes PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../../support/c/include")
target_link_libraries(core-modes PRIVATE core-mode-first core-mode-second)
add_test(NAME core-modes COMMAND core-modes "${POLYGLUE_TEST_CORE_MODE}")

# The program owns the core in the borrowed mode, and each library exports an attach function that hands its forwarders the program's table.
if(POLYGLUE_TEST_CORE_MODE STREQUAL "borrowed")
    target_compile_definitions(core-mode-first PRIVATE POLYGLUE_TEST_BORROWED)
    target_compile_definitions(core-mode-second PRIVATE POLYGLUE_TEST_BORROWED)
    target_compile_definitions(core-modes PRIVATE POLYGLUE_TEST_BORROWED)
    target_link_libraries(core-modes PRIVATE polyglue::owner)
    add_test(NAME borrowed-has-no-core COMMAND "${CMAKE_COMMAND}" -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:core-mode-first> -P "${CMAKE_CURRENT_LIST_DIR}/no-core.cmake")
endif()
