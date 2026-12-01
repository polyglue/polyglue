cmake_minimum_required(VERSION 3.25)
project(PolyGlueIntegration LANGUAGES C CXX)

enable_testing()
set(POLYGLUE_INTEGRATION_FILE "" CACHE FILEPATH "Generated polyglue-integration.cmake of the tally bundle")
include("${POLYGLUE_INTEGRATION_FILE}")

add_executable(integration-check integration-check.cpp counter.cpp)
set_target_properties(integration-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(integration-check PRIVATE -Wall -Wextra -Werror)
polyglue_attach_generated(integration-check)
polyglue_attach_generated(integration-check)
add_test(NAME integration-check COMMAND integration-check)
