cmake_minimum_required(VERSION 3.25)
project(PolyGlueServices LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ services bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(services-native STATIC services-host.cpp)
set_target_properties(services-native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(services-native PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(services-native PUBLIC PolyGlue::cpp)
target_compile_options(services-native PRIVATE -Wall -Wextra -Werror)
