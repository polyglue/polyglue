cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_pairs LANGUAGES C CXX)

include(../generated/support/cmake/polyglue.cmake)

option(PAIRS_CATALYST "Build for Mac Catalyst, which has no CMake system name of its own" OFF)

# The hosts of the platform. A desktop process starts the JVM, CPython and .NET, and an Android app already runs Java and Kotlin.
set(PAIRS_DESKTOP OFF)
set(PAIRS_PLATFORM_HOSTS c cpp)

if(ANDROID)
    list(APPEND PAIRS_PLATFORM_HOSTS java kotlin dart)
elseif(PAIRS_CATALYST OR CMAKE_SYSTEM_NAME MATCHES "^(tvOS|watchOS|visionOS)$")
    list(APPEND PAIRS_PLATFORM_HOSTS objc swift)
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    list(APPEND PAIRS_PLATFORM_HOSTS objc swift dart)
else()
    set(PAIRS_DESKTOP ON)
    list(APPEND PAIRS_PLATFORM_HOSTS java kotlin python csharp dart)

    if(APPLE)
        list(APPEND PAIRS_PLATFORM_HOSTS objc swift)
    endif()
endif()

set(PAIRS_HOSTS "${PAIRS_PLATFORM_HOSTS}" CACHE STRING "The hosts of the app binary. C and C++ are always in it")

# Swift is a library of its own that borrows the core of the app binary, so its code does not compile here.
set(PAIRS_LANGUAGES ${PAIRS_HOSTS})
list(APPEND PAIRS_LANGUAGES c cpp)
list(REMOVE_DUPLICATES PAIRS_LANGUAGES)
list(REMOVE_ITEM PAIRS_LANGUAGES swift)

# Objective-C runs on Apple platforms only and compiles into the app binary with its host.
if("objc" IN_LIST PAIRS_HOSTS)
    enable_language(OBJC OBJCXX)
endif()

# The app binary takes its default name from the module. The $<0:> expression keeps multi-config generators from adding a configuration folder.
add_library(pairs SHARED ../c/c-buffer-consumer.c ../c/c-buffer-partner.c ../c/c-clerk.c ../c/c-consumer.c ../c/c-flow-consumer.c ../c/c-flow-partner.c ../c/c-model-consumer.c ../c/c-model-partner.c ../c/c-object-consumer.c ../c/c-object-partner.c ../c/c-objects.c ../c/c-partner.c ../c/c-slot-consumer.c ../c/c-slot-partner.c ../c/c-stamp-consumer.c ../c/c-stamp-partner.c ../c/c-travel-consumer.c ../c/c-travel-partner.c ../cpp/roster.cpp)
target_include_directories(pairs PRIVATE . ../cpp)
target_compile_definitions(pairs PRIVATE PAIRS_FOLDER="${CMAKE_BINARY_DIR}/lib")

foreach(generated ../modules/units/generated ../modules/roads/generated ../modules/rails/generated ../generated)
    polyglue_add_module(pairs ${generated} LANGUAGES ${PAIRS_LANGUAGES})
endforeach()

if(ANDROID)
    target_sources(pairs PRIVATE ../android/art-host.cpp)
endif()

# The process starts the JVM of this JDK.
if(PAIRS_DESKTOP AND PAIRS_HOSTS MATCHES "(^|;)(java|kotlin)(;|$)")
    file(TO_CMAKE_PATH "$ENV{JAVA_HOME}" JAVA_FOLDER)
    find_file(PAIRS_JVM NAMES jvm.dll libjvm.dylib libjvm.so PATHS "${JAVA_FOLDER}/bin/server" "${JAVA_FOLDER}/lib/server" NO_DEFAULT_PATH REQUIRED)
    target_compile_definitions(pairs PRIVATE PAIRS_JVM="${PAIRS_JVM}" PAIRS_JAR_FOLDER="${CMAKE_BINARY_DIR}/java/lib")
endif()

if("python" IN_LIST PAIRS_HOSTS)
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module Development.Embed)
    target_link_libraries(pairs PRIVATE Python3::Python)
    target_compile_definitions(pairs PRIVATE PAIRS_PYTHON)
endif()

# The SDK of .NET holds the library that starts C# and its headers. The newest installed version comes first.
if("csharp" IN_LIST PAIRS_HOSTS)
    file(TO_CMAKE_PATH "$ENV{DOTNET_ROOT}" DOTNET_FOLDER)
    file(GLOB HOSTFXR_LIBRARIES "${DOTNET_FOLDER}/host/fxr/11.*/*hostfxr*")
    file(GLOB HOSTFXR_HEADERS "${DOTNET_FOLDER}/packs/Microsoft.NETCore.App.Host.*/11.*/runtimes/*/native/hostfxr.h")

    if(NOT HOSTFXR_LIBRARIES OR NOT HOSTFXR_HEADERS)
        message(FATAL_ERROR "DOTNET_ROOT must name the folder of a .NET 11 SDK")
    endif()

    list(SORT HOSTFXR_LIBRARIES COMPARE NATURAL ORDER DESCENDING)
    list(SORT HOSTFXR_HEADERS COMPARE NATURAL ORDER DESCENDING)
    list(GET HOSTFXR_LIBRARIES 0 HOSTFXR_LIBRARY)
    list(GET HOSTFXR_HEADERS 0 HOSTFXR_HEADER)
    cmake_path(GET HOSTFXR_HEADER PARENT_PATH HOSTFXR_INCLUDE)
    target_include_directories(pairs PRIVATE "${HOSTFXR_INCLUDE}")
    target_compile_definitions(pairs PRIVATE PAIRS_HOSTFXR="${HOSTFXR_LIBRARY}")
endif()

target_link_libraries(pairs PRIVATE ${CMAKE_DL_LIBS})

if("swift" IN_LIST PAIRS_HOSTS)
    target_compile_definitions(pairs PRIVATE PAIRS_SWIFT)
endif()

if("objc" IN_LIST PAIRS_HOSTS)
    file(GLOB OBJC_HOST CONFIGURE_DEPENDS ../objc/*.m)
    target_compile_definitions(pairs PRIVATE PAIRS_OBJC)
    target_sources(pairs PRIVATE ${OBJC_HOST})
    set_source_files_properties(${OBJC_HOST} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_include_directories(pairs PRIVATE ../objc)
    set_target_properties(pairs PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
endif()

set_target_properties(pairs PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(pairs PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(pairs PRIVATE -Wall -Wextra -Werror)
    # Strict C11 hides the POSIX sleep and threads that the C host uses.
    target_compile_definitions(pairs PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
endif()

# Dart looks for a framework on macOS. The link leads it to the same file, so the process holds one app binary.
if(APPLE)
    add_custom_command(TARGET pairs POST_BUILD COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/lib/pairs.framework" COMMAND "${CMAKE_COMMAND}" -E create_symlink "../$<TARGET_FILE_NAME:pairs>" "${CMAKE_BINARY_DIR}/lib/pairs.framework/pairs")
endif()

# Without Dart, a small program runs the pairs through the app binary.
if(NOT "dart" IN_LIST PAIRS_HOSTS)
    find_package(Threads REQUIRED)
    target_sources(pairs PRIVATE ../apple/pairs-entry.cpp)
    add_executable(pairs-check ../apple/pairs-check.c)
    target_link_libraries(pairs-check PRIVATE pairs Threads::Threads)
    target_compile_options(pairs-check PRIVATE -Wall -Wextra -Werror)
    set_target_properties(pairs-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF MACOSX_BUNDLE OFF)
endif()
