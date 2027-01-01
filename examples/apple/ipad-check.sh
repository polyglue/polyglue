#!/usr/bin/env bash
# Builds the C, C++, Objective-C and Swift checks for iOS 15.0 and runs them on an iPad simulator. oldest-ios.yml then runs the same programs on iOS 15.5.
# Usage: ipad-check.sh <work directory>
set -euo pipefail

work="$1"
mkdir -p "$work"

uv run --locked polyglue support --config examples/native/module.yaml
uv run --locked polyglue generate --config examples/native/module.yaml
cmake -S examples/native -B "$work/native" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build "$work/native" --parallel 4

# The Objective-C samples and the Swift programs that import them.
objc=examples/apple/objc
export POLYGLUE_SIMULATOR=1
POLYGLUE_CMAKE_ARGUMENTS=-DPOLYGLUE_OPTIONAL_SAMPLE=ON sh examples/apple/objc-sample.sh "$objc/optional/module.yaml" "$objc/optional/generated" "$objc" "$objc/optional/ImportedOptionalCheck.swift" -- -I "$objc/optional"
POLYGLUE_CMAKE_ARGUMENTS=-DPOLYGLUE_TASKS_SAMPLE=ON sh examples/apple/objc-sample.sh "$objc/tasks/module.yaml" "$objc/tasks/generated" "$objc" "$objc/tasks/ImportedTasksCheck.swift"

for sample in Options Tasks; do
    cp "build/apple/$sample-ios-objc/objc-check" "$work/objc-$sample"
    cp "build/apple/$sample-ios-imported" "$work/objc-imported-$sample"
done

device=$(xcrun simctl list devices available -j | jq -er 'first(.devices | to_entries[] | select(.key | contains(".iOS-")) | .value[] | select(.isAvailable and (.name | startswith("iPad"))) | .udid)')
xcrun simctl boot "$device"
trap 'xcrun simctl shutdown "$device"' EXIT
xcrun simctl bootstatus "$device" -b

for check in "$work/native/calculator-c.app/calculator-c" "$work/native/calculator-cpp.app/calculator-cpp" "$work"/objc-*; do
    xcrun simctl spawn "$device" "$check"
done

echo "iPad checks passed"
