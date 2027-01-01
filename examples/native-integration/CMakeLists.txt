cmake_minimum_required(VERSION 3.25)
project(PolyGlueIntegration LANGUAGES C CXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

# Attaching a module or its support twice adds each source once, so the program still links.
add_executable(integration-check integration-check.cpp counter.cpp)
set_target_properties(integration-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(integration-check PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(integration-check generated LANGUAGES cpp)
polyglue_add_module(integration-check generated LANGUAGES cpp)
polyglue_add_support(integration-check LANGUAGES cpp)
add_test(NAME integration-check COMMAND integration-check)

# Each wrong call stops the configuration with its own message.
function(expect_rejection name target language message)
    add_test(NAME ${name} COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_SOURCE_DIR}/rejected" -B "${CMAKE_BINARY_DIR}/${name}" -DPOLYGLUE_TEST_TARGET=${target} -DPOLYGLUE_TEST_LANGUAGE=${language})
    set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${message}")
endfunction()

expect_rejection(unknown-language tally cobol "polyglue_add_support: unknown language cobol")
expect_rejection(missing-target absent cpp "polyglue_add_support: absent is not a target")
expect_rejection(undeclared-language tally python "polyglue_add_support: the support folder has no python")
