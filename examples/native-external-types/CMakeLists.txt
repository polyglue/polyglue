cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeExternalTypes LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

# The C++ location service, the host GeoPoint class and its adapter, and the C functions of the module.
add_library(geo-core STATIC src/location-service.cpp)
set_target_properties(geo-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(geo-core PRIVATE include src)
polyglue_add_module(geo-core generated LANGUAGES c)

add_executable(geo-check src/geo-check.c)
set_target_properties(geo-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(geo-check PRIVATE geo-core)
add_test(NAME geo-check COMMAND geo-check)

if(MSVC)
    target_compile_options(geo-core PRIVATE /W4 /WX)
    target_compile_options(geo-check PRIVATE /W4 /WX)
else()
    target_compile_options(geo-core PRIVATE -Wall -Wextra -Werror)
    target_compile_options(geo-check PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
