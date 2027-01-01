cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcModules LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(generated/support/cmake/polyglue.cmake)

# Both modules of the app go into one library, where the kitchen finds the code of the pantry.
add_library(objc-core STATIC cpp/kitchen.cpp)
polyglue_add_module(objc-core pantry/generated LANGUAGES cpp objc)
polyglue_add_module(objc-core kitchen/generated LANGUAGES cpp objc)
target_compile_options(objc-core PRIVATE -Wall -Wextra -Werror)
set_target_properties(objc-core PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_executable(objc-check modules-check.m objc-scale.m objc-tare-scale.m)
target_compile_options(objc-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(objc-check PRIVATE objc-core)
add_test(NAME objc-modules COMMAND objc-check)
