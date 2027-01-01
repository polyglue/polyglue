cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcGreetings LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(../generated/support/cmake/polyglue.cmake)

add_library(greetings-core STATIC ../cpp/greeter.cpp)
set_target_properties(greetings-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
target_compile_options(greetings-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(greetings-core ../generated LANGUAGES cpp objc)

add_executable(greetings-objc-check greetings-check.m objc-greeter-relay.m objc-greeting-listener.m objc-refusing-listener.m)
target_compile_options(greetings-objc-check PRIVATE -fobjc-arc -Wall -Wextra -Werror)
target_link_libraries(greetings-objc-check PRIVATE greetings-core)
add_test(NAME greetings-objc-check COMMAND greetings-objc-check)
