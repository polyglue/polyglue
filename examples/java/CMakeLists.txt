cmake_minimum_required(VERSION 3.25)
project(polyglue_java_example LANGUAGES C CXX)

include(generated/support/cmake/polyglue.cmake)

# The app binary the generated Java loads, named after the project in polyglue.yaml. It holds the C++ code of the app and the bridge of every module.
add_library(ledger SHARED
    cpp/ledger.cpp
    ../camera/cpp/image-processor.cpp
    ../subscriptions/cpp/battery-monitor.cpp
    ../subscriptions/cpp/level-feed.cpp
    ../subscriptions/cpp/level-meter.cpp
    ../subscriptions/cpp/news-feed.cpp
)

foreach(module . pantry ../camera ../subscriptions)
    polyglue_add_module(ledger ${module}/generated LANGUAGES cpp java)
endforeach()

# The $<0:> expression keeps multi-config generators from adding a configuration folder, so every host finds the library in one place.
set_target_properties(ledger PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(ledger PRIVATE /W4 /WX)
else()
    target_compile_options(ledger PRIVATE -Wall -Wextra -Werror)
endif()
