cmake_minimum_required(VERSION 3.25)
project(PolyGlueNativeTests LANGUAGES C CXX)

enable_testing()
find_package(Threads REQUIRED)
add_subdirectory(../../support support)

add_executable(provider-lifetime provider-lifetime.c)
set_target_properties(provider-lifetime PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(provider-lifetime PRIVATE PolyGlue::runtime)
add_test(NAME provider-lifetime COMMAND provider-lifetime)

add_executable(concurrent-close concurrent-close.cpp)
set_target_properties(concurrent-close PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(concurrent-close PRIVATE PolyGlue::cpp Threads::Threads)
add_test(NAME concurrent-close COMMAND concurrent-close)
set_tests_properties(provider-lifetime concurrent-close PROPERTIES TIMEOUT 10)
