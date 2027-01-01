cmake_minimum_required(VERSION 3.26)
project(atelier-python LANGUAGES CXX)

find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module)
include(generated/support/cmake/polyglue.cmake)

# The app binary is the one extension module of the app, named in polyglue.yaml. It holds the bridge and the C++ implementation of every module, so all of them share one embedded core.
Python3_add_library(atelier MODULE WITH_SOABI cpp/studio.cpp framing/cpp/frame.cpp ../camera/cpp/image-processor.cpp ../http/blocking/cpp/blocking-http-client.cpp ../http/transport/cpp/transport-fixture.cpp ../subscriptions/cpp/news-feed.cpp ../subscriptions/cpp/battery-monitor.cpp ../subscriptions/cpp/level-feed.cpp ../subscriptions/cpp/level-meter.cpp)

foreach(module . framing ../camera ../http/blocking ../http/transport ../subscriptions)
    polyglue_add_module(atelier ${module}/generated LANGUAGES cpp python)
endforeach()

set_target_properties(atelier PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/modules>")

if(WIN32)
    target_link_libraries(atelier PRIVATE ws2_32)
endif()

if(MSVC)
    target_compile_options(atelier PRIVATE /W4 /WX)
else()
    # GCC 13 reports the move of a std::variant whose cases hold optional references, in code of its own standard library. The warning stays visible without ending the build.
    target_compile_options(atelier PRIVATE -Wall -Wextra -Werror $<$<CXX_COMPILER_ID:GNU>:-Wno-error=maybe-uninitialized>)
endif()
