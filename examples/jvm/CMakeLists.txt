cmake_minimum_required(VERSION 3.25)
project(polyglue_jvm_checks LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

# The app binary the generated Kotlin loads, with the name polyglue.yaml gives it. It holds the C++ code of the app and the bridge of every module.
add_library(jvm_checks SHARED
    ../camera/cpp/image-processor.cpp
    ../greetings/cpp/greeter.cpp
    ../http/blocking/cpp/blocking-http-client.cpp
    ../http/transport/cpp/transport-fixture.cpp
    ../paired/cpp/cart.cpp
    ../shelter/cpp/shelter.cpp
)

foreach(module camera greetings http/blocking http/transport shelter)
    polyglue_add_module(jvm_checks ../${module}/generated LANGUAGES cpp kotlin)
endforeach()

# The shop module declares Java and Kotlin, so the app binary holds the bridge of both.
polyglue_add_module(jvm_checks ../paired/generated LANGUAGES cpp java kotlin)

if(WIN32)
    target_link_libraries(jvm_checks PRIVATE ws2_32)
endif()

# The $<0:> expression keeps multi-config generators from adding a configuration folder, so every host finds the library in one place.
set_target_properties(jvm_checks PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(jvm_checks PRIVATE /W4 /WX)
else()
    target_compile_options(jvm_checks PRIVATE -Wall -Wextra -Werror)
endif()
