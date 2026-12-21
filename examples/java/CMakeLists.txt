cmake_minimum_required(VERSION 3.25)
project(polyglue_java_example LANGUAGES C CXX)

set(POLYGLUE_LEDGER_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of examples/java")
set(POLYGLUE_LEDGER_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/java")
set(POLYGLUE_PANTRY_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of examples/java/pantry")
set(POLYGLUE_PANTRY_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/java/pantry")
set(POLYGLUE_CAMERA_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of examples/camera")
set(POLYGLUE_CAMERA_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/camera")
set(POLYGLUE_SUBSCRIPTIONS_JAVA_BUNDLE "" CACHE PATH "Generated Java bundle of examples/subscriptions")
set(POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/subscriptions")

add_subdirectory("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support" support)
include("${POLYGLUE_LEDGER_JAVA_BUNDLE}/support/jni/jni-target.cmake")

if(MSVC)
    set(polyglue_warnings /W4 /WX)
else()
    set(polyglue_warnings -Wall -Wextra -Werror)
endif()

add_library(ledger-fixture OBJECT cpp/ledger.cpp "${POLYGLUE_LEDGER_CPP_BUNDLE}/ledger.cpp")
target_include_directories(ledger-fixture PRIVATE "${POLYGLUE_LEDGER_CPP_BUNDLE}" "${POLYGLUE_PANTRY_CPP_BUNDLE}/include")
target_link_libraries(ledger-fixture PRIVATE polyglue::cpp)
target_compile_options(ledger-fixture PRIVATE ${polyglue_warnings})
set_target_properties(ledger-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

add_library(camera-fixture OBJECT ../camera/cpp/image-processor.cpp "${POLYGLUE_CAMERA_CPP_BUNDLE}/camera.cpp")
target_include_directories(camera-fixture PRIVATE "${POLYGLUE_CAMERA_CPP_BUNDLE}" ../camera/cpp)
target_link_libraries(camera-fixture PRIVATE polyglue::cpp)
target_compile_options(camera-fixture PRIVATE ${polyglue_warnings})
set_target_properties(camera-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

add_library(subscriptions-fixture OBJECT ../subscriptions/cpp/news-feed.cpp ../subscriptions/cpp/battery-monitor.cpp "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}/subscriptions.cpp")
target_include_directories(subscriptions-fixture PRIVATE "${POLYGLUE_SUBSCRIPTIONS_CPP_BUNDLE}" ../subscriptions/cpp)
target_link_libraries(subscriptions-fixture PRIVATE polyglue::cpp)
target_compile_options(subscriptions-fixture PRIVATE ${polyglue_warnings})
set_target_properties(subscriptions-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

# The app binary takes the name the generated support loads, ledger_native by default for the ledger module. The $<0:> expression keeps multi-config generators from adding a configuration folder, so every host finds the library in one place.
# The ledger module imports the pantry module, so the app binary also carries the pantry glue, and the ledger glue includes the pantry header through its include prefix. The camera and subscriptions modules share the same app binary.
add_library(ledger_native SHARED "${POLYGLUE_LEDGER_JAVA_BUNDLE}/ledger-java.cpp" "${POLYGLUE_PANTRY_JAVA_BUNDLE}/pantry-java.cpp" "${POLYGLUE_CAMERA_JAVA_BUNDLE}/camera-java.cpp" "${POLYGLUE_SUBSCRIPTIONS_JAVA_BUNDLE}/subscriptions-java.cpp")
set_source_files_properties("${POLYGLUE_LEDGER_JAVA_BUNDLE}/ledger-java.cpp" PROPERTIES INCLUDE_DIRECTORIES "${POLYGLUE_PANTRY_JAVA_BUNDLE}/include")
target_link_libraries(ledger_native PRIVATE polyglue::cpp polyglue::jni ledger-fixture camera-fixture subscriptions-fixture)
target_compile_options(ledger_native PRIVATE ${polyglue_warnings})
set_target_properties(ledger_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
