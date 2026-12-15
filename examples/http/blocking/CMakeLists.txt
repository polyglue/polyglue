cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpBlocking LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing the generated C++ bindings of the blocking module")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of the blocking module, which adds the C# app binary")
set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Directory containing the generated Java bindings of the blocking module, which adds the JVM app binary")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

# The blocking C++ client, which every host links next to its own generated bindings.
add_library(blocking-core STATIC cpp/blocking-http-client.cpp "${POLYGLUE_GENERATED_DIR}/blocking.cpp")
set_target_properties(blocking-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(blocking-core PUBLIC "${POLYGLUE_GENERATED_DIR}" cpp)
target_link_libraries(blocking-core PUBLIC polyglue::cpp)

if(WIN32)
    target_link_libraries(blocking-core PUBLIC ws2_32)
endif()

if(MSVC)
    target_compile_options(blocking-core PRIVATE /W4 /WX)
else()
    target_compile_options(blocking-core PRIVATE -Wall -Wextra -Werror)
endif()

# The C and C++ worker checks. The fixture server's port is their only argument.
if(NOT WIN32)
    add_executable(blocking-c-check c/worker-check.c)
    set_target_properties(blocking-c-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF LINKER_LANGUAGE CXX)
    target_compile_options(blocking-c-check PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(blocking-c-check PRIVATE blocking-core)

    add_executable(blocking-cpp-check cpp/worker-check.cpp)
    set_target_properties(blocking-cpp-check PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_compile_options(blocking-cpp-check PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(blocking-cpp-check PRIVATE blocking-core)
endif()

# The app binary the generated C# loads with P/Invoke, or the one the JVM loads with System.loadLibrary.
if(POLYGLUE_CSHARP_BUNDLE)
    include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")
    add_library(blocking_native SHARED "${POLYGLUE_CSHARP_BUNDLE}/blocking-csharp.cpp")
    target_include_directories(blocking_native PRIVATE "${POLYGLUE_CSHARP_BUNDLE}")
    target_link_libraries(blocking_native PRIVATE blocking-core polyglue::csharp)
    set_target_properties(blocking_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
elseif(POLYGLUE_JAVA_BUNDLE)
    include("${POLYGLUE_JAVA_BUNDLE}/support/jni/jni-target.cmake")
    add_library(blocking_native SHARED "${POLYGLUE_JAVA_BUNDLE}/blocking-java.cpp")
    target_include_directories(blocking_native PRIVATE "${POLYGLUE_JAVA_BUNDLE}")
    target_link_libraries(blocking_native PRIVATE blocking-core polyglue::jni)
    set_target_properties(blocking_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
endif()
