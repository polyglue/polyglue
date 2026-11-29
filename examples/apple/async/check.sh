#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/swift-async"}
device=${2:-}
mkdir -p "$work/modules"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
uv run --locked polyglue generate --target swift --config examples/native-async/module.yaml --output "$work/swift"
uv run --locked polyglue generate --target cpp --config examples/native-async/module.yaml --output "$work/cpp"

set --
if [ -n "$device" ]; then
    arch=$(uname -m)
    deployment=18.0
    set -- -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$arch" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
fi
cmake -S "$example" -B "$work/native" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$work/native" --parallel

set --
if [ -n "$device" ]; then
    sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
    set -- -sdk "$sdk" -target "$arch-apple-ios$deployment-simulator"
fi
bundle="$work/swift"
swiftc "$@" -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$bundle/native-abi" -Xcc "-I$bundle/support/c/include" -parse-as-library -module-name AsyncBindings -emit-module -emit-module-path "$work/modules/AsyncBindings.swiftmodule" -emit-library -static "$bundle/polyglue-native.swift" "$bundle/support/swift/"*.swift -o "$work/modules/libAsyncBindings.a"
swiftc "$@" -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$bundle/native-abi" -I "$work/modules" -I "$example" -Xcc "-I$bundle/support/c/include" -parse-as-library "$example/AsyncCheck.swift" "$work/modules/libAsyncBindings.a" "$work/native/libswift-async-fixture.a" "$work/native/support/libpolyglue-runtime.a" -lc++ -o "$work/async-check"

if [ -n "$device" ]; then
    xcrun simctl spawn "$device" "$work/async-check"
else
    "$work/async-check"
fi
