cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleModules LANGUAGES C CXX)

set(POLYGLUE_DOMAIN_DIR "" CACHE PATH "Directory containing the generated domain C++ bindings")
set(POLYGLUE_REPOSITORY_DIR "" CACHE PATH "Directory containing the generated repository C++ bindings")
add_subdirectory("${POLYGLUE_REPOSITORY_DIR}/support" support)

add_library(modules-core STATIC users.cpp "${POLYGLUE_REPOSITORY_DIR}/include/app/repository/repository.cpp")
set_target_properties(modules-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(modules-core PUBLIC "${POLYGLUE_DOMAIN_DIR}/include" "${POLYGLUE_REPOSITORY_DIR}/include")
target_compile_options(modules-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(modules-core PUBLIC polyglue::cpp)
