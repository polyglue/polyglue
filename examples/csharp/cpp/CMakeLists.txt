cmake_minimum_required(VERSION 3.25)
project(PolyGlueLedger LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

# The app binary the generated C# loads with P/Invoke: the C++ code and C# bridge of every module, so they share one runtime. Its name is ledger, the default for the ledger project.
add_library(ledger SHARED ledger.cpp ../rates/cpp/converter.cpp ../../camera/cpp/image-processor.cpp ../../subscriptions/cpp/news-feed.cpp ../../subscriptions/cpp/battery-monitor.cpp ../../subscriptions/cpp/level-feed.cpp ../../subscriptions/cpp/level-meter.cpp)

foreach(module .. ../rates ../../camera ../../subscriptions)
    polyglue_add_module(ledger ${module}/generated LANGUAGES cpp csharp)
endforeach()

# The generated code of the ledger module includes the rental period adapter of this folder.
target_include_directories(ledger PRIVATE .)
set_target_properties(ledger PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(ledger PRIVATE /W4 /WX)
else()
    target_compile_options(ledger PRIVATE -Wall -Wextra -Werror)
endif()
