cmake_minimum_required(VERSION 3.25)
project(PolyGlueFlutterAudio LANGUAGES C CXX)

set(POLYGLUE_DART_BUNDLE "" CACHE PATH "Generated Dart playback bundle")
set(POLYGLUE_SWIFT_BUNDLE "" CACHE PATH "Generated Swift playback bundle")
set(POLYGLUE_KOTLIN_BUNDLE "" CACHE PATH "Generated Kotlin playback bundle")
add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)

find_package(Threads REQUIRED)
add_library(playback SHARED "${POLYGLUE_DART_BUNDLE}/polyglue-dart.cpp" "${POLYGLUE_DART_BUNDLE}/support/dart/dart-bridge.cpp")
target_include_directories(playback PRIVATE "${POLYGLUE_DART_BUNDLE}" "${POLYGLUE_DART_BUNDLE}/support/dart/include")
target_compile_options(playback PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror>")
target_link_libraries(playback PRIVATE PolyGlue::cpp Threads::Threads)
set_target_properties(playback PROPERTIES CXX_EXTENSIONS OFF)

if(ANDROID)
    include("${POLYGLUE_KOTLIN_BUNDLE}/support/jni/jni-target.cmake")
    target_sources(playback PRIVATE "${POLYGLUE_KOTLIN_BUNDLE}/polyglue-kotlin.cpp" bind-audio.cpp)
    target_link_libraries(playback PRIVATE PolyGlue::jni)
elseif(APPLE)
    enable_language(Swift)
    target_sources(playback PRIVATE
        "${POLYGLUE_SWIFT_BUNDLE}/polyglue-native.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueAsyncCancellation.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueAsyncNotification.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueProvider.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueProviderStorage.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueRuntimeError.swift"
        "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueValue.swift"
        FlutterAudioPlayer.swift
        bind-audio.swift
    )
    target_include_directories(playback PRIVATE "${POLYGLUE_SWIFT_BUNDLE}/native-abi")
    target_compile_options(playback PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:-swift-version;6;-warnings-as-errors>")
    set_target_properties(playback PROPERTIES Swift_MODULE_NAME PlaybackBindings)
else()
    message(FATAL_ERROR "Flutter audio supports Android and Apple hosts")
endif()
