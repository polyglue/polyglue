cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleCallbacks LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_library(callbacks-core STATIC downloader.cpp counter.cpp checker.cpp "${POLYGLUE_GENERATED_DIR}/callbacks.cpp")
set_target_properties(callbacks-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(callbacks-core PUBLIC "${POLYGLUE_GENERATED_DIR}")
target_compile_options(callbacks-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(callbacks-core PUBLIC polyglue::cpp)
