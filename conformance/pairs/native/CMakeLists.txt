cmake_minimum_required(VERSION 3.25)
project(polyglue_conformance_pairs LANGUAGES C CXX)

set(POLYGLUE_BUNDLES "" CACHE PATH "Directory of the generated bundles, one per target and module, such as cpp-pairs")

option(PAIRS_CATALYST "Build for Mac Catalyst, which has no CMake system name of its own" OFF)

# The hosts of the platform. A desktop process starts the JVM, CPython and .NET, and an Android app already runs Java and Kotlin.
set(PAIRS_DESKTOP ON)
set(PAIRS_JAVA ON)
set(PAIRS_DART ON)

if(ANDROID)
    set(PAIRS_DESKTOP OFF)
elseif(PAIRS_CATALYST OR CMAKE_SYSTEM_NAME MATCHES "^(iOS|tvOS|watchOS|visionOS)$")
    set(PAIRS_DESKTOP OFF)
    set(PAIRS_JAVA OFF)

    if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(PAIRS_DART OFF)
    endif()
endif()

add_subdirectory("${POLYGLUE_BUNDLES}/cpp-pairs/support" support)

if(PAIRS_JAVA)
    include("${POLYGLUE_BUNDLES}/kotlin-pairs/support/jni/jni-target.cmake")
endif()

if(PAIRS_DESKTOP)
    find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter Development.Module Development.Embed)

    # The SDK of .NET holds the library that starts C# and its headers. The newest installed version comes first.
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

    # The process starts the JVM of this JDK.
    file(TO_CMAKE_PATH "$ENV{JAVA_HOME}" JAVA_FOLDER)
    find_file(PAIRS_JVM NAMES jvm.dll libjvm.dylib libjvm.so PATHS "${JAVA_FOLDER}/bin/server" "${JAVA_FOLDER}/lib/server" NO_DEFAULT_PATH REQUIRED)
endif()

set(MODULE_HEADERS)

foreach(module units roads rails)
    list(APPEND MODULE_HEADERS "${POLYGLUE_BUNDLES}/cpp-${module}/include")
endforeach()

# The app binary takes its default name from the module. The $<0:> expression keeps multi-config generators from adding a configuration folder.
add_library(pairs_native SHARED ../c/c-buffer-consumer.c ../c/c-buffer-partner.c ../c/c-clerk.c ../c/c-consumer.c ../c/c-flow-consumer.c ../c/c-flow-partner.c ../c/c-model-consumer.c ../c/c-model-partner.c ../c/c-object-consumer.c ../c/c-object-partner.c ../c/c-objects.c ../c/c-partner.c ../c/c-slot-consumer.c ../c/c-slot-partner.c ../c/c-stamp-consumer.c ../c/c-stamp-partner.c ../c/c-travel-consumer.c ../c/c-travel-partner.c ../cpp/roster.cpp "${POLYGLUE_BUNDLES}/cpp-pairs/pairs.cpp")
target_include_directories(pairs_native PRIVATE "${POLYGLUE_BUNDLES}/cpp-pairs" ${MODULE_HEADERS} . ../cpp)
target_link_libraries(pairs_native PRIVATE polyglue::cpp)
target_compile_definitions(pairs_native PRIVATE PAIRS_FOLDER="${CMAKE_BINARY_DIR}/lib")

if(PAIRS_JAVA)
    target_link_libraries(pairs_native PRIVATE polyglue::jni)

    foreach(module units roads rails pairs)
        target_sources(pairs_native PRIVATE "${POLYGLUE_BUNDLES}/java-${module}/${module}-java.cpp" "${POLYGLUE_BUNDLES}/kotlin-${module}/${module}-kotlin.cpp")
    endforeach()
endif()

if(ANDROID)
    target_sources(pairs_native PRIVATE ../android/art-host.cpp)
endif()

if(PAIRS_DESKTOP)
    target_include_directories(pairs_native PRIVATE "${HOSTFXR_INCLUDE}")
    target_link_libraries(pairs_native PRIVATE Python3::Python ${CMAKE_DL_LIBS})
    target_compile_definitions(pairs_native PRIVATE PAIRS_DESKTOP PAIRS_HOSTFXR="${HOSTFXR_LIBRARY}" PAIRS_JVM="${PAIRS_JVM}" PAIRS_JAR_FOLDER="${CMAKE_BINARY_DIR}/java/lib")

    foreach(module units roads rails pairs)
        foreach(target python csharp)
            include("${POLYGLUE_BUNDLES}/${target}-${module}/polyglue-integration.cmake")
            cmake_language(CALL polyglue_attach_${module} pairs_native)
        endforeach()
    endforeach()
endif()

# Objective-C runs on Apple platforms only and compiles into the app binary with its host.
if(APPLE)
    enable_language(OBJC OBJCXX)

    foreach(module units roads rails pairs)
        include("${POLYGLUE_BUNDLES}/objc-${module}/polyglue-integration.cmake")
        cmake_language(CALL polyglue_attach_${module} pairs_native)
    endforeach()

    file(GLOB OBJC_HOST CONFIGURE_DEPENDS ../objc/*.m)
    target_sources(pairs_native PRIVATE ${OBJC_HOST})
    set_source_files_properties(${OBJC_HOST} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_include_directories(pairs_native PRIVATE ../objc)
    set_target_properties(pairs_native PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
endif()

# The packages of Dart find each other through the output folder of each module, so their bundles stay there.
if(PAIRS_DART)
    foreach(module units roads rails pairs)
        if(module STREQUAL "pairs")
            set(module_folder "${CMAKE_CURRENT_SOURCE_DIR}/..")
        else()
            set(module_folder "${CMAKE_CURRENT_SOURCE_DIR}/../modules/${module}")
        endif()

        include("${module_folder}/generated/dart/polyglue-integration.cmake")
        cmake_language(CALL polyglue_attach_${module} pairs_native)
    endforeach()
endif()

set_target_properties(pairs_native PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib$<0:>")

if(MSVC)
    target_compile_options(pairs_native PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(pairs_native PRIVATE -Wall -Wextra -Werror)
    # Strict C11 hides the POSIX sleep and threads that the C host uses.
    target_compile_definitions(pairs_native PRIVATE $<$<COMPILE_LANGUAGE:C>:_POSIX_C_SOURCE=200809L>)
endif()

# Dart looks for a framework on macOS. The link leads it to the same file, so the process holds one app binary.
if(APPLE)
    add_custom_command(TARGET pairs_native POST_BUILD COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/lib/pairs_native.framework" COMMAND "${CMAKE_COMMAND}" -E create_symlink "../$<TARGET_FILE_NAME:pairs_native>" "${CMAKE_BINARY_DIR}/lib/pairs_native.framework/pairs_native")
endif()

# Without Dart, a small program runs the pairs through the app binary.
if(NOT PAIRS_DART)
    target_sources(pairs_native PRIVATE ../apple/pairs-entry.cpp)
    add_executable(pairs-check ../apple/pairs-check.c)
    target_link_libraries(pairs-check PRIVATE pairs_native)
    target_compile_options(pairs-check PRIVATE -Wall -Wextra -Werror)
    set_target_properties(pairs-check PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF MACOSX_BUNDLE OFF)
endif()
