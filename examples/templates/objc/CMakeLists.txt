cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcTemplates LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(../generated/support/cmake/polyglue.cmake)

add_executable(stamps-check stamps-check.m)
polyglue_add_module(stamps-check ../generated LANGUAGES objc)
target_compile_options(stamps-check PRIVATE -fobjc-arc -Wall -Wextra -Werror)
set_target_properties(stamps-check PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
add_test(NAME stamps-check COMMAND stamps-check)
