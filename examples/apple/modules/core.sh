#!/bin/sh
# Generates both modules and builds their C++ core as the binary target of Package.swift, for macOS and the iOS simulator.
# Usage: core.sh <build folder>
set -eu

work="$1"
sdk=examples/apple/modules
polyglue="${POLYGLUE:-uv run --locked polyglue}"
$polyglue support --config "$sdk/polyglue.yaml"
$polyglue generate --config "$sdk/polyglue.yaml"
set --

for platform in macosx iphonesimulator; do
    system=Darwin

    if [ "$platform" = iphonesimulator ]; then
        system=iOS
    fi

    cmake -S "$sdk/cpp" -B "$work/$platform" "-DCMAKE_SYSTEM_NAME=$system" "-DCMAKE_OSX_SYSROOT=$platform" "-DCMAKE_OSX_ARCHITECTURES=$(uname -m)" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release
    cmake --build "$work/$platform" --parallel "${POLYGLUE_JOBS:-4}" --target modules-core
    set -- "$@" -library "$work/$platform/libmodules-core.a"
done

rm -rf "$sdk/sdk/AccountsCore.xcframework"
xcodebuild -create-xcframework "$@" -output "$sdk/sdk/AccountsCore.xcframework"
