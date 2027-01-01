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
    generated="$(dirname "$config")/generated"
    support="$generated/support"
    work="$output/$fixture"

    ${POLYGLUE:-uv run --locked polyglue} support --config "$config"
    ${POLYGLUE:-uv run --locked polyglue} generate --config "$config"

    set --
    if [ -n "$device" ]; then
        arch=$(uname -m)
        deployment=15.0
        set -- -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$arch" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
    fi
    cmake -S "$example" -B "$work/native" -DCMAKE_BUILD_TYPE=Release "$@"
    cmake --build "$work/native" --parallel "${POLYGLUE_JOBS:-4}"

    set --
    if [ -n "$device" ]; then
        set -- -sdk "$sdk" -target "$arch-apple-ios$deployment-simulator"
    fi
    library="$work/modules/lib$module.a"
    sh examples/apple/swift-module.sh "$generated" "$support" "$work/modules" "$@"
    swiftc "$@" -swift-version 6 -warnings-as-errors -module-cache-path "$work/cache" -I "$generated/c" -I "$support/c/include" -I "$work/modules" -I "$example" -parse-as-library "$example/"*.swift "$library" "$work/modules/libPolyGlue.a" "$work/native/libswift-$fixture-fixture.a" "$work/native/libpolyglue-runtime.a" -lc++ -o "$work/check"

    if [ -n "$device" ]; then
        xcrun simctl spawn "$device" "$work/check"
    else
        "$work/check"
    fi
}

run_fixture async examples/native-async/apple.yaml AsyncExample
run_fixture result examples/native-result/apple.yaml Auth
run_fixture optional examples/native-optional/apple.yaml Preferences
run_fixture arrays examples/native-arrays/apple.yaml Arrays
run_fixture lists examples/native-lists/apple-scalar-lists.yaml ScalarLists
run_fixture value-lists examples/native-lists/apple.yaml Lists
