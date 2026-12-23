#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
# The pubspec of the app reaches the generated plugin through a relative path, so the build folder is a folder of build/.
work=${1:-"$repo/build/flutter-audio"}
. "$example/../target.sh"
select_flutter_target "${2:-macos}"
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
for target in dart flutter kotlin; do
    uv run --locked polyglue generate --target "$target" --config examples/flutter/audio/polyglue.yaml
done
bundle="$repo/examples/audio/generated/dart"
uv run --locked polyglue generate --target cpp --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/cpp"
assets="$work/app/native/$(flutter_binary_folder)"
if [ "$platform" = android ]; then
    configure_flutter_native_target -S "$example/native" -B "$work/native-$architecture" -DPOLYGLUE_DART_BUNDLE="$bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DPOLYGLUE_KOTLIN_BUNDLE="$repo/examples/audio/generated/kotlin"
    cmake --build "$work/native-$architecture" --parallel

    if [ ! -f "$work/app/android/app/build.gradle.kts" ]; then
        flutter create --platforms=android --empty --no-pub --org polyglue.example --project-name polyglue_flutter_audio "$work/app"
    fi

    kotlin="$work/app/android/app/src/main/kotlin"
    cp "$example/android/"*.kt "$kotlin/polyglue/example/polyglue_flutter_audio/"
    cp "$repo/examples/audio/android/AndroidAudioPlayer.kt" "$kotlin/polyglue/example/"
    mkdir -p "$assets"
    cp "$work/native-$architecture/libplayback.so" "$assets/"

    align_flutter_android_ndk "$work/app"
else
    swift_flags="-module-cache-path \"$work/swift-cache\""
    if [ "$platform" = ios ]; then
        sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
        swift_flags="$swift_flags -sdk \"$sdk\" -target $architecture-apple-ios$deployment-simulator"
    fi

    uv run --locked polyglue generate --target swift --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/swift"
    configure_flutter_native_target -S "$example/native" -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DPOLYGLUE_SWIFT_BUNDLE="$work/swift" "-DCMAKE_Swift_FLAGS=$swift_flags"
    cmake --build "$work/native" --parallel

    if [ ! -f "$work/app/$platform/Runner.xcodeproj/project.pbxproj" ]; then
        flutter create --platforms="$platform" --empty --no-pub --project-name polyglue_flutter_audio "$work/app"
    fi

    # The Xcode project of the Flutter template compiles only the files it lists, so both classes go into its application delegate.
    if [ "$platform" = ios ]; then
        cat "$example/ios/SecondEngine.swift" "$example/ios/AppDelegate.swift" >"$work/app/ios/Runner/AppDelegate.swift"
    fi

    mkdir -p "$assets"
    cp "$work/native/libplayback.dylib" "$assets/"
    select_flutter_xcode_deployment "$work"
fi

mkdir -p "$work/app/integration_test"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$work/app/lib/"
cp "$example/integration_test/audio_test.dart" "$work/app/integration_test/"

cd "$work/app"
flutter pub get --enforce-lockfile
flutter analyze
run_flutter_test integration_test/audio_test.dart
