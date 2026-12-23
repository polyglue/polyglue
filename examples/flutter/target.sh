select_flutter_target() {
    device=$1
    case "$device" in
        android:*)
            platform=android
            device=${device#android:}
            android_sdk=${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK directory}
            android_ndk=30.0.16248370
            android_abi=$("$android_sdk/platform-tools/adb" -s "$device" shell getprop ro.product.cpu.abi)
            case "$android_abi" in
                arm64-v8a) architecture=arm64 ;;
                x86_64) architecture=x64 ;;
                *) printf 'Unsupported Android ABI %s\n' "$android_abi" >&2; return 1 ;;
            esac
            ;;
        macos)
            platform=macos
            deployment=15.0
            deployment_setting=MACOSX_DEPLOYMENT_TARGET
            architecture=$(uname -m)
            ;;
        linux | windows)
            platform=$device
            architecture=$(uname -m)
            ;;
        *)
            platform=ios
            deployment=18.0
            deployment_setting=IPHONEOS_DEPLOYMENT_TARGET
            architecture=$(uname -m)
            ;;
    esac
}

configure_flutter_native_target() {
    case "$platform" in
        android)
            ndk="$android_sdk/ndk/$android_ndk"
            set -- "$@" -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$android_abi" -DANDROID_PLATFORM=24
            ;;
        macos)
            set -- "$@" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
            ;;
        ios)
            set -- "$@" -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$architecture" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
            ;;
        windows)
            # MSVC comes from the Visual Studio generator, which needs no developer prompt.
            cmake -DCMAKE_BUILD_TYPE=Release "$@"
            return
            ;;
    esac

    cmake -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
}

# The Flutter app builds with the same NDK as the native library and the Kotlin example, instead of the Flutter template default.
align_flutter_android_ndk() {
    gradle="$1/android/app/build.gradle.kts"
    if ! grep -Fq "ndkVersion = \"$android_ndk\"" "$gradle"; then
        printf '\nandroid {\n    ndkVersion = "%s"\n}\n' "$android_ndk" >>"$gradle"
    fi
}

# The support plugin finds the app binary of each platform and architecture in this folder, below the one the pubspec of the app names.
flutter_binary_folder() {
    case "$architecture" in
        aarch64) binary_architecture=arm64 ;;
        x86_64) binary_architecture=x64 ;;
        *) binary_architecture=$architecture ;;
    esac

    case "$platform" in
        ios) printf 'ios/iphonesimulator/%s' "$binary_architecture" ;;
        *) printf '%s/%s' "$platform" "$binary_architecture" ;;
    esac
}

select_flutter_xcode_deployment() {
    printf '%s = %s\n' "$deployment_setting" "$deployment" >"$1/deployment.xcconfig"
    XCODE_XCCONFIG_FILE="$1/deployment.xcconfig"
    export XCODE_XCCONFIG_FILE
}

run_flutter_test() {
    test_source=$1
    if [ "$platform" != ios ]; then
        flutter test -d "$device" "$test_source" --no-pub --reporter expanded
        return
    fi

    cp "$example/../ios/RunnerTests.swift" ios/RunnerTests/RunnerTests.swift
    flutter build ios --config-only --simulator --debug --no-pub --dart-define=INTEGRATION_TEST_SHOULD_REPORT_RESULTS_TO_NATIVE=true --target "$test_source"

    results=$(mktemp -d "$work/ios-results.XXXXXX")
    test_status=0
    xcodebuild test -workspace ios/Runner.xcworkspace -scheme Runner -destination "platform=iOS Simulator,id=$device,arch=$architecture" -derivedDataPath "$work/xctest" -resultBundlePath "$results/tests.xcresult" -parallel-testing-enabled NO -quiet || test_status=$?
    if [ "$test_status" -ne 0 ]; then
        xcrun xcresulttool get test-results summary --path "$results/tests.xcresult" >&2 || :
        xcrun simctl spawn "$device" log show --last 5m --style compact --predicate 'process == "Runner"' | tail -100 >&2
        return "$test_status"
    fi

    xcrun xcresulttool get test-results summary --path "$results/tests.xcresult" >"$results/summary.json"
    uv run --project "$repo" --locked python - "$results/summary.json" <<'PY'
import json
import sys
from pathlib import Path

summary = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
print(f"XCTest {summary['result'].lower()} with {summary['passedTests']} passing tests")
if summary["result"] != "Passed" or summary["passedTests"] == 0:
    raise SystemExit(1)
PY
}
