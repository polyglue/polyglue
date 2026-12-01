cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleGenerics LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_library(catalog-core STATIC catalog.cpp "${POLYGLUE_GENERATED_DIR}/polyglue-native.cpp")
set_target_properties(catalog-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(catalog-core PUBLIC "${POLYGLUE_GENERATED_DIR}")
target_compile_options(catalog-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(catalog-core PUBLIC PolyGlue::cpp)
