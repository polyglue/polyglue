cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeExternalValues LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_executable(tour-check tour-check.cpp)
set_target_properties(tour-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(tour-check PRIVATE "${POLYGLUE_GENERATED_DIR}" include)

if(MSVC)
    target_compile_options(tour-check PRIVATE /W4 /WX)
else()
    target_compile_options(tour-check PRIVATE -Wall -Wextra -Werror)
endif()

find_package(Threads REQUIRED)
target_link_libraries(tour-check PRIVATE polyglue::cpp Threads::Threads)
add_test(NAME tour-check COMMAND tour-check)
