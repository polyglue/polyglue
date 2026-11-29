cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcFixture LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
add_subdirectory("${POLYGLUE_OBJC_BUNDLE}/support" support)
include("${POLYGLUE_OBJC_BUNDLE}/support/objc/objc-target.cmake")

file(GLOB generated_sources CONFIGURE_DEPENDS "${POLYGLUE_OBJC_BUNDLE}/objc/*.mm")
add_library(objc-bindings STATIC ${generated_sources})
target_include_directories(objc-bindings PUBLIC "${POLYGLUE_OBJC_BUNDLE}/objc")
target_compile_options(objc-bindings PRIVATE -fobjc-arc -Wall -Wextra -Werror)
target_link_libraries(objc-bindings PUBLIC PolyGlue::objc)
set_target_properties(objc-bindings PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)

add_library(cpp-fixture STATIC ../../native/calculator-interop.cpp)
target_include_directories(cpp-fixture PUBLIC ../../native PRIVATE "${POLYGLUE_CPP_BUNDLE}")
target_link_libraries(cpp-fixture PUBLIC PolyGlue::cpp)

add_executable(objc-calculator-check calculator-check.m objc-calculator.m)
target_compile_options(objc-calculator-check PRIVATE -fobjc-arc -Wall -Wextra -Werror -fmodules "-fmodules-cache-path=${CMAKE_CURRENT_BINARY_DIR}/clang-cache")
target_link_libraries(objc-calculator-check PRIVATE objc-bindings cpp-fixture)
add_test(NAME objc-calculator COMMAND objc-calculator-check)
