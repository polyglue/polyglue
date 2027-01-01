cmake_minimum_required(VERSION 3.25)
project(PolyGlueAppleFixture LANGUAGES C CXX)

include(../native/generated/support/cmake/polyglue.cmake)

add_library(apple-fixture STATIC ../native/calculator-interop.cpp ../native/apple/calculator-fixture.cpp)
polyglue_add_module(apple-fixture ../native/generated LANGUAGES cpp swift)

add_library(apple-nominal-fixture STATIC ../nominal/household-interop.cpp ../nominal/fixture/configuration-fixture.cpp)
polyglue_add_module(apple-nominal-fixture ../nominal/generated LANGUAGES cpp swift)

add_library(apple-values-fixture STATIC ../native-values/values-interop.cpp ../native-values/fixture/store-fixture.cpp)
polyglue_add_module(apple-values-fixture ../native-values/generated LANGUAGES cpp swift)

set_target_properties(apple-fixture apple-nominal-fixture apple-values-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
