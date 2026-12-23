cmake_minimum_required(VERSION 3.25)
project(PolyGlueLedger LANGUAGES C CXX)

set(POLYGLUE_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of ledger")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of ledger")
set(POLYGLUE_RATES_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of rates")
set(POLYGLUE_RATES_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of rates")
set(POLYGLUE_CAMERA_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of camera")
set(POLYGLUE_CAMERA_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of camera")
set(POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE "" CACHE PATH "Directory containing the generated C++ bindings of subscriptions")
set(POLYGLUE_SUBSCRIPTIONS_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of subscriptions")

if(NOT POLYGLUE_CPP_BUNDLE OR NOT POLYGLUE_CSHARP_BUNDLE OR NOT POLYGLUE_RATES_CPP_BUNDLE OR NOT POLYGLUE_RATES_CSHARP_BUNDLE OR NOT POLYGLUE_CAMERA_CPP_BUNDLE OR NOT POLYGLUE_CAMERA_CSHARP_BUNDLE OR NOT POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE OR NOT POLYGLUE_SUBSCRIPTIONS_CSHARP_BUNDLE)
    message(FATAL_ERROR "Set POLYGLUE_CPP_BUNDLE, POLYGLUE_CSHARP_BUNDLE, POLYGLUE_RATES_CPP_BUNDLE, POLYGLUE_RATES_CSHARP_BUNDLE, POLYGLUE_CAMERA_CPP_BUNDLE, POLYGLUE_CAMERA_CSHARP_BUNDLE, POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE and POLYGLUE_SUBSCRIPTIONS_CSHARP_BUNDLE to the generated bundles")
endif()

add_subdirectory("${POLYGLUE_CPP_BUNDLE}/support" support)
include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")

# The app binary the generated C# loads with P/Invoke: the C++ code and C# glue of every module, so they share one runtime. Its name is ledger_native, the default for the ledger project.
add_library(ledger_native SHARED ledger.cpp ../rates/cpp/converter.cpp "${POLYGLUE_CPP_BUNDLE}/ledger.cpp" "${POLYGLUE_CSHARP_BUNDLE}/ledger-csharp.cpp" "${POLYGLUE_RATES_CPP_BUNDLE}/include/rates/rates.cpp" "${POLYGLUE_RATES_CSHARP_BUNDLE}/rates-csharp.cpp" ../../camera/cpp/image-processor.cpp "${POLYGLUE_CAMERA_CPP_BUNDLE}/camera.cpp" "${POLYGLUE_CAMERA_CSHARP_BUNDLE}/camera-csharp.cpp" ../../subscriptions/cpp/news-feed.cpp ../../subscriptions/cpp/battery-monitor.cpp "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}/subscriptions.cpp" "${POLYGLUE_SUBSCRIPTIONS_CSHARP_BUNDLE}/subscriptions-csharp.cpp")
target_include_directories(ledger_native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${POLYGLUE_CPP_BUNDLE}" "${POLYGLUE_CSHARP_BUNDLE}" "${POLYGLUE_RATES_CPP_BUNDLE}/include" "${POLYGLUE_CAMERA_CPP_BUNDLE}" ../../camera/cpp "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}" ../../subscriptions/cpp)
target_link_libraries(ledger_native PRIVATE polyglue::csharp)
set_target_properties(ledger_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(ledger_native PRIVATE /W4 /WX)
else()
    target_compile_options(ledger_native PRIVATE -Wall -Wextra -Werror)
endif()
