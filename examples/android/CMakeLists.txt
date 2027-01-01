cmake_minimum_required(VERSION 3.25)
project(polyglue_android_checks LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

# The app binary the generated Kotlin loads, with the name polyglue.yaml gives it. It holds the C++ code of the app and the bridge of every module.
add_library(android_checks SHARED
    array-fixture.cpp
    async-fixture.cpp
    audio-fixture.cpp
    calculator-fixture.cpp
    meter-fixture.cpp
    nominal-fixture.cpp
    optional-fixture.cpp
    player-fixture.cpp
    registry-fixture.cpp
    result-fixture.cpp
    values-fixture.cpp
    ../collections/cpp/catalog.cpp
    ../greetings/cpp/greeter.cpp
    ../inventory/cpp/inventory.cpp
    ../linked-modules/kitchen/cpp/kitchen.cpp
    ../meter/cpp/meter.cpp
    ../native/calculator-interop.cpp
    ../native-arrays/array-provider.cpp
    ../native-async/managed-fixture.cpp
    ../native-optional/managed-fixture.cpp
    ../native-result/login-provider.cpp
    ../native-result/managed-fixture.cpp
    ../native-values/values-interop.cpp
    ../nominal/household-interop.cpp
    ../paired/cpp/cart.cpp
    ../player/native/player-core.cpp
    ../registry/native/services-core.cpp
    ../schedule/cpp/planner.cpp
    ../shelter/cpp/shelter.cpp
    ../subscriptions/cpp/battery-monitor.cpp
    ../subscriptions/cpp/level-feed.cpp
    ../subscriptions/cpp/level-meter.cpp
    ../subscriptions/cpp/news-feed.cpp
)

foreach(module audio collections greetings inventory linked-modules/kitchen linked-modules/pantry meter native native-arrays native-async native-optional native-result native-values nominal player registry schedule shelter subscriptions templates)
    polyglue_add_module(android_checks ../${module}/generated LANGUAGES cpp kotlin)
endforeach()

# The shop module declares Java and Kotlin, so the app binary holds the bridge of both.
polyglue_add_module(android_checks ../paired/generated LANGUAGES cpp java kotlin)

target_include_directories(android_checks PRIVATE ../native ../player/native ../registry/native)
target_compile_options(android_checks PRIVATE -Wall -Wextra -Werror)
