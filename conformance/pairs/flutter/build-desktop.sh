#!/bin/sh
set -eu

# Builds the Flutter host for macOS, Linux or Windows and prints the path of its program. The generated Dart packages already exist.
example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
platform=$1
# The pubspec of the app reaches the Dart host through a relative path, so the build folder is fixed.
app="$example/../../../build/flutter-pairs/app"

{
    if [ ! -d "$app/$platform" ]; then
        flutter create --platforms="$platform" --empty --no-pub --project-name pairs_flutter "$app"

        # The Flutter engine exports a part of an unwinder, so the program loads the whole one of GCC first and C++ exceptions keep working.
        if [ "$platform" = linux ]; then
            printf '\n%s\n' 'target_link_options(${BINARY_NAME} PRIVATE "LINKER:--push-state,--no-as-needed,-lgcc_s,--pop-state")' >>"$app/linux/runner/CMakeLists.txt"
        fi
    fi

    cp "$example/pubspec.yaml" "$example/pubspec.lock" "$app/"
    cp "$example/lib/"*.dart "$app/lib/"

    # The process starts the JVM, CPython and .NET of the machine, which the sandbox and the hardened runtime of a store app would refuse.
    if [ "$platform" = macos ]; then
        cp "$example/macos/Release.entitlements" "$app/macos/Runner/"
        printf 'MACOSX_DEPLOYMENT_TARGET = 15.0\nENABLE_HARDENED_RUNTIME = NO\n' >"$app/../deployment.xcconfig"
        XCODE_XCCONFIG_FILE="$app/../deployment.xcconfig"
        export XCODE_XCCONFIG_FILE
    fi

    cd "$app"
    flutter pub get --enforce-lockfile
    flutter analyze
    flutter build "$platform" --release
} >&2

case "$platform" in
    macos) printf '%s\n' "$app/build/macos/Build/Products/Release/pairs_flutter.app/Contents/MacOS/pairs_flutter" ;;
    linux) printf '%s\n' "$app"/build/linux/*/release/bundle/pairs_flutter ;;
    windows) printf '%s\n' "$app"/build/windows/*/runner/Release/pairs_flutter.exe ;;
esac
