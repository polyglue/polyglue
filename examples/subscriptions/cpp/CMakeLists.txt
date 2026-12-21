cmake_minimum_required(VERSION 3.25)
project(PolyGlueSubscriptions LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing generated native bindings")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

add_library(subscriptions-core STATIC news-feed.cpp battery-monitor.cpp "${POLYGLUE_GENERATED_DIR}/subscriptions.cpp")
set_target_properties(subscriptions-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(subscriptions-core PUBLIC "${POLYGLUE_GENERATED_DIR}")
target_compile_options(subscriptions-core PRIVATE -Wall -Wextra -Werror)
target_link_libraries(subscriptions-core PUBLIC polyglue::cpp)

add_executable(subscriptions-check subscriptions-check.cpp)
set_target_properties(subscriptions-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(subscriptions-check PRIVATE -Wall -Wextra -Werror)
target_link_libraries(subscriptions-check PRIVATE subscriptions-core)
add_test(NAME subscriptions-check COMMAND subscriptions-check)

add_executable(subscriptions-check-c subscriptions-check.c)
set_target_properties(subscriptions-check-c PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON LINKER_LANGUAGE CXX)
target_compile_options(subscriptions-check-c PRIVATE -Wall -Wextra -Werror)
target_link_libraries(subscriptions-check-c PRIVATE subscriptions-core)
add_test(NAME subscriptions-check-c COMMAND subscriptions-check-c)
