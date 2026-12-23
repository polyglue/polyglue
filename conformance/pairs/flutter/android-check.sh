#!/bin/sh
set -eu

# Runs every ordered pair of C, C++, Java, Kotlin, Dart and Flutter in a Flutter app on an Android emulator and writes the passed cases to a file. The generated bundles already exist.
example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
pairs=$(CDPATH='' cd -- "$example/.." && pwd -P)
bundles=$(CDPATH='' cd -- "$1" && pwd -P)
device=$2
output=$3
# The pubspec of the app reaches the Dart host through a relative path, so the build folder is fixed.
app="$pairs/../../build/flutter-pairs/app"
package=conformance.pairs.pairs_flutter
android_sdk=${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK directory}

device_shell() {
    "$android_sdk/platform-tools/adb" -s "$device" "$@"
}

android_abi=$(device_shell shell getprop ro.product.cpu.abi)
case "$android_abi" in
    arm64-v8a) architecture=arm64 ;;
    x86_64) architecture=x64 ;;
    *) printf 'Unsupported Android ABI %s\n' "$android_abi" >&2; exit 1 ;;
esac

cmake -G Ninja -S "$pairs/native" -B "$bundles/android/native" -DPOLYGLUE_BUNDLES="$bundles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$android_sdk/ndk/30.0.16248370/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$android_abi" -DANDROID_PLATFORM=26
cmake --build "$bundles/android/native" --parallel
rm -rf "$bundles/android/jniLibs"
mkdir -p "$bundles/android/jniLibs/$android_abi"
cp "$bundles/android/native/lib/libpairs_native.so" "$bundles/android/jniLibs/$android_abi/"

if [ ! -d "$app/android" ]; then
    flutter create --platforms=android --org conformance.pairs --empty --no-pub --project-name pairs_flutter "$app"
    printf '\napply(from = "pairs.gradle")\n' >>"$app/android/app/build.gradle.kts"
fi

cp "$example/pubspec.yaml" "$example/pubspec.lock" "$app/"
cp "$example/lib/"*.dart "$app/lib/"
cp "$example/android/pairs.gradle" "$app/android/app/"
cp "$example/android/MainActivity.kt" "$app/android/app/src/main/kotlin/conformance/pairs/pairs_flutter/"
export PAIRS_BUNDLES="$bundles" PAIRS_SOURCES="$pairs"
(cd "$app" && flutter pub get --enforce-lockfile && flutter analyze && flutter build apk --debug --target-platform "android-$architecture")

# CheckJNI is always on in a debuggable app.
device_shell install -r "$app/build/app/outputs/flutter-apk/app-debug.apk"
device_shell shell pm clear "$package"
device_shell logcat -c
device_shell shell am start -W -n "$package/.MainActivity"
waited=0

# The app ends itself after the last pair, or after a failure.
while [ -n "$(device_shell shell pidof "$package" || :)" ]; do
    if [ "$waited" -ge 1200 ]; then
        printf 'The pairs did not end in %s seconds\n' "$waited" >&2
        device_shell logcat -d | tail -200 >&2
        device_shell shell am force-stop "$package"
        exit 1
    fi

    sleep 2
    waited=$((waited + 2))
done

if ! device_shell logcat -d -s flutter:I | grep -F 'Ordered pairs of c, cpp, java, kotlin, dart, flutter passed'; then
    device_shell logcat -d | tail -200 >&2
    exit 1
fi

device_shell exec-out run-as "$package" cat code_cache/pairs.txt >"$output"
