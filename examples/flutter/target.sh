select_flutter_target() {
    device=$1
    case "$device" in
        android:*)
            platform=android
            device=${device#android:}
            android_sdk=${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK directory}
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
            ndk="$android_sdk/ndk/28.2.13676358"
            set -- "$@" -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$android_abi" -DANDROID_PLATFORM=24
            ;;
        macos)
            set -- "$@" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
            ;;
        ios)
            set -- "$@" -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$architecture" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
            ;;
    esac

    cmake -G Ninja -DCMAKE_BUILD_TYPE=Release "$@"
}

select_flutter_xcode_deployment() {
    printf '%s = %s\n' "$deployment_setting" "$deployment" >"$1/deployment.xcconfig"
    XCODE_XCCONFIG_FILE="$1/deployment.xcconfig"
    export XCODE_XCCONFIG_FILE
}
