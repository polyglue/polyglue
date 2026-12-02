cmake_minimum_required(VERSION 3.25)
project(polyglue_jvm_fixture LANGUAGES C CXX)

set(POLYGLUE_SHELTER_KOTLIN_BUNDLE "" CACHE PATH "Generated Kotlin bundle of examples/shelter")
set(POLYGLUE_SHELTER_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/shelter")
set(POLYGLUE_GREETINGS_KOTLIN_BUNDLE "" CACHE PATH "Generated Kotlin bundle of examples/greetings")
set(POLYGLUE_GREETINGS_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/greetings")
set(POLYGLUE_CAMERA_KOTLIN_BUNDLE "" CACHE PATH "Generated Kotlin bundle of examples/camera")
set(POLYGLUE_CAMERA_CPP_BUNDLE "" CACHE PATH "Generated C++ bundle of examples/camera")

add_subdirectory("${POLYGLUE_SHELTER_KOTLIN_BUNDLE}/support" support)
include("${POLYGLUE_SHELTER_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")

if(MSVC)
    set(polyglue_warnings /W4 /WX)
else()
    set(polyglue_warnings -Wall -Wextra -Werror)
endif()

add_library(greetings-fixture OBJECT ../greetings/cpp/greeter.cpp "${POLYGLUE_GREETINGS_CPP_BUNDLE}/greetings.cpp")
target_include_directories(greetings-fixture PRIVATE "${POLYGLUE_GREETINGS_CPP_BUNDLE}")
target_link_libraries(greetings-fixture PRIVATE polyglue::cpp)
target_compile_options(greetings-fixture PRIVATE ${polyglue_warnings})
set_target_properties(greetings-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

add_library(shelter-fixture OBJECT ../shelter/cpp/shelter.cpp "${POLYGLUE_SHELTER_CPP_BUNDLE}/shelter.cpp")
target_include_directories(shelter-fixture PRIVATE "${POLYGLUE_SHELTER_CPP_BUNDLE}")
target_link_libraries(shelter-fixture PRIVATE polyglue::cpp)
target_compile_options(shelter-fixture PRIVATE ${polyglue_warnings})
set_target_properties(shelter-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

add_library(camera-fixture OBJECT ../camera/cpp/image-processor.cpp "${POLYGLUE_CAMERA_CPP_BUNDLE}/camera.cpp")
target_include_directories(camera-fixture PRIVATE "${POLYGLUE_CAMERA_CPP_BUNDLE}" ../camera/cpp)
target_link_libraries(camera-fixture PRIVATE polyglue::cpp)
target_compile_options(camera-fixture PRIVATE ${polyglue_warnings})
set_target_properties(camera-fixture PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

# The app binary takes the name polyglue.yaml gives it, so the generated support loads it on the first call. The $<0:> expression keeps multi-config generators from adding a configuration folder, so every host finds the library in one place.
add_library(jvm_checks SHARED "${POLYGLUE_GREETINGS_KOTLIN_BUNDLE}/greetings-kotlin.cpp" "${POLYGLUE_SHELTER_KOTLIN_BUNDLE}/shelter-kotlin.cpp" "${POLYGLUE_CAMERA_KOTLIN_BUNDLE}/camera-kotlin.cpp")
target_link_libraries(jvm_checks PRIVATE polyglue::cpp polyglue::jni greetings-fixture shelter-fixture camera-fixture)
target_compile_options(jvm_checks PRIVATE ${polyglue_warnings})
set_target_properties(jvm_checks PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
