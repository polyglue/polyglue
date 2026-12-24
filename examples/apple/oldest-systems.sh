#!/bin/sh
# Compiles generated Swift and Objective-C for the oldest system of every Apple platform, where using a newer API without a check is an error.
# The scenes module restricts its types to newer systems and uses them in every kind of declaration, and studio imports them.
# Usage: oldest-systems.sh <swift|objc> <work directory>
set -eu

language="$1"
work="$2"
availability=examples/apple/availability
mkdir -p "$work"

for module in scenes studio; do
    uv run --locked polyglue generate --target "$language" --config "$availability/$module/module.yaml" --output "$work/$module"
done

# The Mac Catalyst target compiles against the macOS SDK.
for platform in macosx:arm64-apple-macosx12.0 iphonesimulator:arm64-apple-ios15.0-simulator appletvsimulator:arm64-apple-tvos15.0-simulator watchsimulator:arm64-apple-watchos8.0-simulator xrsimulator:arm64-apple-xros1.0-simulator macosx:arm64-apple-ios15.0-macabi; do
    target=${platform#*:}
    SDKROOT=$(xcrun --sdk "${platform%%:*}" --show-sdk-path)
    export SDKROOT

    if [ "$language" = swift ]; then
        sh examples/apple/swift-module.sh "$work/scenes" "$work/$target" -target "$target"
        sh examples/apple/swift-module.sh "$work/studio" "$work/$target" -target "$target" -Xcc "-I$work/scenes/native-abi"
    else
        for module in scenes studio; do
            bundle="$work/$module"

            find "$bundle/objc" "$bundle/support/objc" -name "*.mm" | while read -r source; do
                clang++ -target "$target" -std=c++20 -fobjc-arc -Wall -Wextra -Werror -Wunguarded-availability-new -fsyntax-only -I "$bundle/include" -I "$bundle/objc" -I "$work/scenes/include" -I "$work/scenes/objc" -I "$bundle/support/c/include" -I "$bundle/support/cpp/include" -I "$bundle/support/objc/include" "$source"
            done
        done
    fi

    echo "$language compiles for $target"
done
