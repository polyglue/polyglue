cmake_minimum_required(VERSION 3.25)
project(PolyGlueHttpTransport LANGUAGES C CXX)

set(POLYGLUE_GENERATED_DIR "" CACHE PATH "Directory containing the generated C++ bindings of the transport module")
set(POLYGLUE_CSHARP_BUNDLE "" CACHE PATH "Directory containing the generated C# bindings of the transport module, which adds the C# app binary")
set(POLYGLUE_JAVA_BUNDLE "" CACHE PATH "Directory containing the generated Java bindings of the transport module, which adds the JVM app binary")
add_subdirectory("${POLYGLUE_GENERATED_DIR}/support" support)

# The C++ side of the transport check, which every managed host links next to its own generated bindings.
add_library(transport-core STATIC cpp/transport-fixture.cpp "${POLYGLUE_GENERATED_DIR}/transport.cpp")
set_target_properties(transport-core PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(transport-core PRIVATE "${POLYGLUE_GENERATED_DIR}" cpp)

if(MSVC)
    target_compile_options(transport-core PRIVATE /W4 /WX)
else()
    target_compile_options(transport-core PRIVATE -Wall -Wextra -Werror)
endif()

target_link_libraries(transport-core PUBLIC polyglue::cpp)

# The app binary the generated C# loads with P/Invoke: the check and the C# glue, which share one runtime.
if(POLYGLUE_CSHARP_BUNDLE)
    include("${POLYGLUE_CSHARP_BUNDLE}/support/csharp/csharp-target.cmake")
    add_library(transport_native SHARED "${POLYGLUE_CSHARP_BUNDLE}/transport-csharp.cpp")
    target_include_directories(transport_native PRIVATE "${POLYGLUE_GENERATED_DIR}" "${POLYGLUE_CSHARP_BUNDLE}")
    target_link_libraries(transport_native PRIVATE transport-core polyglue::csharp)
    set_target_properties(transport_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
elseif(POLYGLUE_JAVA_BUNDLE)
    # The app binary the JVM loads with System.loadLibrary: the check and the JNI glue, which share one runtime.
    include("${POLYGLUE_JAVA_BUNDLE}/support/jni/jni-target.cmake")
    add_library(transport_native SHARED "${POLYGLUE_JAVA_BUNDLE}/transport-java.cpp")
    target_include_directories(transport_native PRIVATE "${POLYGLUE_GENERATED_DIR}" "${POLYGLUE_JAVA_BUNDLE}")
    target_link_libraries(transport_native PRIVATE transport-core polyglue::jni)
    set_target_properties(transport_native PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")
endif()
