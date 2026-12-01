cmake_minimum_required(VERSION 3.25)
project(PolyGluePlayer LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Generated C++ player bundle")
add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)

add_library(player-core STATIC player-core.cpp)
set_target_properties(player-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(player-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${POLYGLUE_CPP_BUNDLE}")
target_compile_options(player-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(player-core PUBLIC polyglue::cpp)

# The Apple checks reach the C++ core through the static operations of apple.yaml.
option(POLYGLUE_APPLE_FIXTURE "Build the static fixture operations the Apple checks call" OFF)
if(POLYGLUE_APPLE_FIXTURE)
    target_sources(player-core PRIVATE ../apple/player-core.cpp "${POLYGLUE_CPP_BUNDLE}/polyglue-native.cpp")
endif()

add_executable(player-cpp player-cpp.cpp)
set_target_properties(player-cpp PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(player-cpp PRIVATE -Wall -Wextra -Werror)
target_link_libraries(player-cpp PRIVATE player-core)
add_test(NAME player-cpp COMMAND player-cpp)

add_executable(player-c player-c.c)
set_target_properties(player-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(player-c PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_compile_options(player-c PRIVATE -Wall -Wextra -Werror)
target_link_libraries(player-c PRIVATE polyglue::runtime Threads::Threads)
add_test(NAME player-c COMMAND player-c)
