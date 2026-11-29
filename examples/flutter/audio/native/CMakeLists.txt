cmake_minimum_required(VERSION 3.25)
project(PolyGlueFlutterAudio LANGUAGES C CXX Swift)

set(POLYGLUE_DART_BUNDLE "" CACHE PATH "Generated Dart playback bundle")
set(POLYGLUE_SWIFT_BUNDLE "" CACHE PATH "Generated Swift playback bundle")
add_subdirectory("${POLYGLUE_DART_BUNDLE}/support" support)

add_library(playback SHARED
    "${POLYGLUE_DART_BUNDLE}/polyglue-dart.cpp"
    "${POLYGLUE_DART_BUNDLE}/support/dart/dart-bridge.cpp"
    "${POLYGLUE_SWIFT_BUNDLE}/polyglue-native.swift"
    "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueProvider.swift"
    "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueProviderStorage.swift"
    "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueRuntimeError.swift"
    "${POLYGLUE_SWIFT_BUNDLE}/support/swift/PolyGlueValue.swift"
    FlutterAudioPlayer.swift
    bind-audio.swift
)
target_include_directories(playback PRIVATE "${POLYGLUE_DART_BUNDLE}" "${POLYGLUE_DART_BUNDLE}/support/dart/include" "${POLYGLUE_SWIFT_BUNDLE}/native-abi")
target_compile_options(playback PRIVATE "$<$<COMPILE_LANGUAGE:Swift>:-swift-version;6;-warnings-as-errors>")
target_compile_options(playback PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Werror>")
target_link_libraries(playback PRIVATE PolyGlue::cpp)
set_target_properties(playback PROPERTIES CXX_EXTENSIONS OFF Swift_MODULE_NAME PlaybackBindings)
