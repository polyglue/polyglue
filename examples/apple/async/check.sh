#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
output=${1:-"$repo/build/swift-async"}
device=${2:-}

cd "$repo"
mkdir -p "$output"
output=$(CDPATH='' cd -- "$output" && pwd -P)

if [ -n "$device" ]; then
    sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
    export SDKROOT="$sdk"
fi

run_fixture() {
    fixture=$1
    config=$2
    module=$3
    example="$repo/examples/apple/$fixture"
    work="$output/$fixture"
    mkdir -p "$work/modules"

    uv run --locked polyglue generate --target swift --config "$config" --output "$work/swift"
    uv run --locked polyglue generate --target cpp --config "$config" --output "$work/cpp"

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
        set -- -sdk "$sdk" -target "$arch-apple-ios$deployment-simulator"
    fi
    bundle="$work/swift"
    library="$work/modules/lib$module.a"
    swiftc "$@" -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$bundle/native-abi" -Xcc "-I$bundle/support/c/include" -parse-as-library -module-name "$module" -emit-module -emit-module-path "$work/modules/$module.swiftmodule" -emit-library -static "$bundle/polyglue-native.swift" "$bundle/support/swift/"*.swift -o "$library"
    swiftc "$@" -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$bundle/native-abi" -I "$work/modules" -I "$example" -Xcc "-I$bundle/support/c/include" -parse-as-library "$example/"*.swift "$library" "$work/native/libswift-$fixture-fixture.a" "$work/native/support/libpolyglue-runtime.a" -lc++ -o "$work/check"

    if [ -n "$device" ]; then
        xcrun simctl spawn "$device" "$work/check"
    else
        "$work/check"
    fi
}

run_fixture async examples/native-async/apple.yaml AsyncBindings
run_fixture result examples/native-result/apple.yaml ResultBindings
run_fixture optional examples/native-optional/apple.yaml OptionalBindings
run_fixture arrays examples/native-arrays/apple.yaml ArrayBindings
run_fixture lists examples/native-lists/apple-scalar-lists.yaml ListBindings
run_fixture value-lists examples/native-lists/apple.yaml ValueListBindings
