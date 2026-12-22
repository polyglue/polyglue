cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeExternalTypes LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_C_BUNDLE "" CACHE PATH "Directory containing the generated C bindings")
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings")

if(NOT POLYGLUE_C_BUNDLE OR NOT POLYGLUE_CPP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_C_BUNDLE and POLYGLUE_CPP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

# The C++ location service, the host GeoPoint class and its adapter, and the C ABI the generated C++ exports.
add_library(geo-core STATIC src/location-service.cpp "${POLYGLUE_CPP_BUNDLE}/geo.cpp")
set_target_properties(geo-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(geo-core PRIVATE "${POLYGLUE_CPP_BUNDLE}" include src)
target_link_libraries(geo-core PUBLIC polyglue::cpp)

add_executable(geo-check src/geo-check.c)
set_target_properties(geo-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(geo-check PRIVATE "${POLYGLUE_C_BUNDLE}")
target_link_libraries(geo-check PRIVATE geo-core)
add_test(NAME geo-check COMMAND geo-check)

if(MSVC)
    target_compile_options(geo-core PRIVATE /W4 /WX)
    target_compile_options(geo-check PRIVATE /W4 /WX)
else()
    target_compile_options(geo-core PRIVATE -Wall -Wextra -Werror)
    target_compile_options(geo-check PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
