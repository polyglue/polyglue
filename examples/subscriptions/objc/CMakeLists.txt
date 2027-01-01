cmake_minimum_required(VERSION 3.25)
project(PolyGlueObjcSubscriptions LANGUAGES C CXX OBJC OBJCXX)

enable_testing()
include(../../generated/support/cmake/polyglue.cmake)

add_library(subscriptions-core STATIC ../cpp/news-feed.cpp ../cpp/battery-monitor.cpp ../cpp/level-feed.cpp ../cpp/level-meter.cpp)
set_target_properties(subscriptions-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
target_compile_options(subscriptions-core PRIVATE -Wall -Wextra -Werror)
polyglue_add_module(subscriptions-core ../generated LANGUAGES cpp objc)

add_executable(subscriptions-objc-check subscriptions-check.m objc-limit-auditor.m objc-neighbor.m objc-reader.m objc-slow-listener.m)
target_compile_options(subscriptions-objc-check PRIVATE -fobjc-arc -Wall -Wextra -Werror)
target_link_libraries(subscriptions-objc-check PRIVATE subscriptions-core)
add_test(NAME subscriptions-objc-check COMMAND subscriptions-objc-check)
