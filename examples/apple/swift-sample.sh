#!/bin/sh
# Builds one Swift sample and leaves its program in build/apple/<Swift module>-check: the C++ core with CMake, the generated module and the Swift code of the app.
# Usage: swift-sample.sh <project or module YAML> <generated folder> <CMake folder> <core target> <Swift file>... [-- extra swiftc arguments...]
set -eu

config="$1"
generated="$2"
native="$3"
core="$4"
shift 4
work="$PWD/build/apple"
support="$generated/support"
polyglue="${POLYGLUE:-uv run --locked polyglue}"

if [ "$config" != "-" ]; then
    $polyglue support --config "$config"
    $polyglue generate --config "$config" --target cpp
    $polyglue generate --config "$config" --target swift
fi

# A sample of the project in examples/polyglue.yaml shares its support folder.
if [ ! -d "$support" ]; then
    support=examples/generated/support
fi

module=$(sed -n 's/^module \(.*\)C {$/\1/p' "$generated/c/module.modulemap")
cmake -S "$native" -B "$work/$module-native" -DCMAKE_BUILD_TYPE=Release ${POLYGLUE_CMAKE_ARGUMENTS:-}
cmake --build "$work/$module-native" --parallel "${POLYGLUE_JOBS:-4}" --target "$core"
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

sh examples/apple/swift-module.sh "$generated" "$support" "$work/modules" "$@"

# The app compiles the file that creates the classes the IDL names, and links the one that declares them.
if [ -d "$generated/swift/implementations" ]; then
    sources="$sources $(ls "$generated"/swift/implementations/*.swift) $work/modules/$module-implementations.o"
fi

swiftc -swift-version 6 -warnings-as-errors $library -module-cache-path "$work/cache" -I "$generated/c" -I "$support/c/include" -I "$work/modules" $sources "$work/modules/lib$module.a" "$work/modules/libPolyGlue.a" "$work/$module-native/lib$core.a" "$work/$module-native/libpolyglue-runtime.a" -lc++ "$@" -o "$work/$module-check"
