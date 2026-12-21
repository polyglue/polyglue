#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/flutter-audio"}
. "$example/../target.sh"
select_flutter_target "${2:-macos}"
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
uv run --locked polyglue generate --target dart --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/bundle"
uv run --locked polyglue generate --target cpp --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/cpp"
if [ "$platform" = android ]; then
    uv run --locked polyglue generate --target kotlin --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/kotlin"
    configure_flutter_native_target -S "$example/native" -B "$work/native-$architecture" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DPOLYGLUE_KOTLIN_BUNDLE="$work/kotlin"
    cmake --build "$work/native-$architecture" --parallel

    if [ ! -f "$work/app/android/app/build.gradle.kts" ]; then
        flutter create --platforms=android --empty --no-pub --org polyglue.example --project-name polyglue_flutter_audio "$work/app"
    fi

    kotlin="$work/app/android/app/src/main/kotlin"
    cp "$example/android/"*.kt "$kotlin/polyglue/example/polyglue_flutter_audio/"
    cp "$repo/examples/audio/android/AndroidAudioPlayer.kt" "$kotlin/polyglue/example/"
    cp -R "$work/kotlin/kotlin/". "$kotlin/"
    java="$work/app/android/app/src/main/java"
    mkdir -p "$kotlin/polyglue/support/kotlin" "$java/polyglue/support" "$work/app/native/$architecture"
    cp "$work/kotlin/support/kotlin/"*.kt "$kotlin/polyglue/support/kotlin/"
    cp "$work/kotlin/support/jvm/polyglue/support/"*.java "$java/polyglue/support/"
    cp "$work/native-$architecture/libplayback.so" "$work/app/native/$architecture/"

    align_flutter_android_ndk "$work/app"
    gradle="$work/app/android/app/build.gradle.kts"
    if ! grep -Fq 'kotlinx-coroutines-core' "$gradle"; then
        cat >>"$gradle" <<'GRADLE'

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
}
GRADLE
    fi
else
    swift_flags="-module-cache-path \"$work/swift-cache\""
    if [ "$platform" = ios ]; then
        sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
        swift_flags="$swift_flags -sdk \"$sdk\" -target $architecture-apple-ios$deployment-simulator"
    fi

    uv run --locked polyglue generate --target swift --config examples/flutter/audio/polyglue.yaml --module playback --output "$work/swift"
    configure_flutter_native_target -S "$example/native" -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DPOLYGLUE_SWIFT_BUNDLE="$work/swift" "-DCMAKE_Swift_FLAGS=$swift_flags"
    cmake --build "$work/native" --parallel

    if [ ! -f "$work/app/$platform/Runner.xcodeproj/project.pbxproj" ]; then
        flutter create --platforms="$platform" --empty --no-pub --project-name polyglue_flutter_audio "$work/app"
    fi

    mkdir -p "$work/app/native"
    cp "$work/native/libplayback.dylib" "$work/app/native/"
    select_flutter_xcode_deployment "$work"
fi

mkdir -p "$work/app/hook" "$work/app/integration_test"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$work/app/lib/"
cp "$example/hook/build.dart" "$work/app/hook/"
cp "$example/integration_test/audio_test.dart" "$work/app/integration_test/"

cd "$work/app"
flutter pub get --enforce-lockfile
flutter analyze
run_flutter_test integration_test/audio_test.dart
