#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/flutter-audio"}
device=${2:-macos}
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
uv run --locked polyglue generate --target dart --config examples/audio/module.yaml --output "$work/bundle"
case "$device" in
android:*)
    platform=android
    device=${device#android:}
    android_sdk=${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK directory}
    ndk="$android_sdk/ndk/28.2.13676358"
    abi=$("$android_sdk/platform-tools/adb" -s "$device" shell getprop ro.product.cpu.abi)
    case "$abi" in
        arm64-v8a) architecture=arm64 ;;
        x86_64) architecture=x64 ;;
        *) printf 'Unsupported Android ABI %s\n' "$abi" >&2; exit 1 ;;
    esac

    uv run --locked polyglue generate --target kotlin --config examples/audio/module.yaml --output "$work/kotlin"
    cmake -G Ninja -S "$example/native" -B "$work/native-$architecture" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_KOTLIN_BUNDLE="$work/kotlin" -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$abi" -DANDROID_PLATFORM=24 -DCMAKE_BUILD_TYPE=Release
    cmake --build "$work/native-$architecture" --parallel

    if [ ! -f "$work/app/android/app/build.gradle.kts" ]; then
        flutter create --platforms=android --empty --no-pub --org polyglue.example --project-name polyglue_flutter_audio "$work/app"
    fi

    kotlin="$work/app/android/app/src/main/kotlin"
    cp "$example/android/"*.kt "$kotlin/polyglue/example/polyglue_flutter_audio/"
    cp "$repo/examples/audio/android/AndroidAudioPlayer.kt" "$kotlin/polyglue/example/"
    cp -R "$work/kotlin/kotlin/". "$kotlin/"
    mkdir -p "$kotlin/polyglue/support" "$work/app/native/$architecture"
    cp "$work/kotlin/support/kotlin/"*.kt "$work/kotlin/support/kotlin-async/"*.kt "$kotlin/polyglue/support/"
    cp "$work/native-$architecture/libplayback.so" "$work/app/native/$architecture/"

    gradle="$work/app/android/app/build.gradle.kts"
    if ! grep -Fq 'kotlinx-coroutines-core' "$gradle"; then
        cat >>"$gradle" <<'GRADLE'

dependencies {
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-core:1.10.2")
}
GRADLE
    fi
    ;;
macos)
    platform=macos
    deployment=15.0
    deployment_setting=MACOSX_DEPLOYMENT_TARGET
    swift_flags="-module-cache-path \"$work/swift-cache\""
    set --
    ;;
*)
    platform=ios
    deployment=18.0
    deployment_setting=IPHONEOS_DEPLOYMENT_TARGET
    arch=$(uname -m)
    sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
    swift_flags="-module-cache-path \"$work/swift-cache\" -sdk \"$sdk\" -target $arch-apple-ios$deployment-simulator"
    set -- -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$arch"
    ;;
esac

if [ "$platform" != android ]; then
    uv run --locked polyglue generate --target swift --config examples/audio/module.yaml --output "$work/swift"
    cmake -G Ninja -S "$example/native" -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_SWIFT_BUNDLE="$work/swift" "-DCMAKE_Swift_FLAGS=$swift_flags" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment" -DCMAKE_BUILD_TYPE=Release "$@"
    cmake --build "$work/native" --parallel

    if [ ! -f "$work/app/$platform/Runner.xcodeproj/project.pbxproj" ]; then
        flutter create --platforms="$platform" --empty --no-pub --project-name polyglue_flutter_audio "$work/app"
    fi

    mkdir -p "$work/app/native"
    cp "$work/native/libplayback.dylib" "$work/app/native/"
    printf '%s = %s\n' "$deployment_setting" "$deployment" >"$work/deployment.xcconfig"
    export XCODE_XCCONFIG_FILE="$work/deployment.xcconfig"
fi

mkdir -p "$work/app/hook" "$work/app/integration_test"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$work/app/lib/"
cp "$example/hook/build.dart" "$work/app/hook/"
cp "$example/integration_test/audio_test.dart" "$work/app/integration_test/"

cd "$work/app"
flutter pub get --enforce-lockfile
flutter analyze
flutter test -d "$device" integration_test/audio_test.dart --no-pub --reporter expanded
