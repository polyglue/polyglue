#!/bin/sh
# Builds one Objective-C sample and leaves its program in build/apple/<module>-objc/objc-check. Given Swift files, it also builds the Swift program that imports the Objective-C API, in build/apple/<module>-imported.
# With POLYGLUE_SIMULATOR=1 both programs are for the iOS 15.0 simulator, and their names say ios-objc and ios-imported.
# Usage: objc-sample.sh <project or module YAML> <generated folder> <CMake folder> [Swift file...] [-- extra swiftc arguments...]
set -eu

config="$1"
generated="$2"
native="$3"
shift 3
support="$generated/support"
polyglue="${POLYGLUE:-uv run --locked polyglue}"

if [ "$config" != "-" ]; then
    $polyglue support --config "$config"
    $polyglue generate --config "$config" --target cpp
    $polyglue generate --config "$config" --target objc
fi

# A sample of the project in examples/polyglue.yaml shares its support folder.
if [ ! -d "$support" ]; then
    support=examples/generated/support
fi

module=$(sed -n 's/^module \(.*\) {$/\1/p' "$generated/objc/module.modulemap")
name="$module"
platform=""
target=""

if [ -n "${POLYGLUE_SIMULATOR:-}" ]; then
    name="$module-ios"
    platform="-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES=$(uname -m) -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_MACOSX_BUNDLE=OFF"
    target="-target $(uname -m)-apple-ios15.0-simulator"
    SDKROOT=$(xcrun --sdk iphonesimulator --show-sdk-path)
    export SDKROOT
fi

work="$PWD/build/apple/$name-objc"
cmake -S "$native" -B "$work" -DCMAKE_BUILD_TYPE=Release $platform ${POLYGLUE_CMAKE_ARGUMENTS:-}
cmake --build "$work" --parallel "${POLYGLUE_JOBS:-4}"

sources=""
library=""

while [ $# -gt 0 ] && [ "$1" != "--" ]; do
    sources="$sources $1"

    if grep -q "^@main" "$1"; then
        library="-parse-as-library"
    fi

    shift
done

[ $# -eq 0 ] || shift

if [ -z "$sources" ]; then
    exit 0
fi

# The linker keeps the classes and the categories of a static library only with -ObjC.
swiftc $target -swift-version 6 -warnings-as-errors $library -module-cache-path "$PWD/build/apple/cache" -I "$generated/objc" -I "$support/objc/include" -I "$support/c/include" $sources "$work/libobjc-core.a" "$work/libpolyglue-runtime.a" -framework Foundation -lc++ -Xlinker -ObjC "$@" -o "$PWD/build/apple/$name-imported"
