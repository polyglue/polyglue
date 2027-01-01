#!/bin/sh
# Compiles generated Swift and Objective-C for the oldest system of every Apple platform, where using a newer API without a check is an error. The Objective-C run compiles the PolyGlue runtime for them too.
# The scenes module restricts its types to newer systems and uses them in every kind of declaration, and studio imports them.
# Usage: oldest-systems.sh <swift|objc> <work directory>
set -eu

language="$1"
work="$2"
availability=examples/apple/availability
support="$availability/generated/support"
scenes="$availability/scenes/generated"
studio="$availability/studio/generated"
mkdir -p "$work"

${POLYGLUE:-uv run --locked polyglue} support --config "$availability/polyglue.yaml"

for module in scenes studio; do
    ${POLYGLUE:-uv run --locked polyglue} generate --config "$availability/polyglue.yaml" --module "$module" --target cpp
    ${POLYGLUE:-uv run --locked polyglue} generate --config "$availability/polyglue.yaml" --module "$module" --target "$language"
done

# The Mac Catalyst target compiles against the macOS SDK.
for platform in macosx:arm64-apple-macosx12.0 iphonesimulator:arm64-apple-ios15.0-simulator appletvsimulator:arm64-apple-tvos15.0-simulator watchsimulator:arm64-apple-watchos8.0-simulator xrsimulator:arm64-apple-xros1.0-simulator macosx:arm64-apple-ios15.0-macabi; do
    target=${platform#*:}
    SDKROOT=$(xcrun --sdk "${platform%%:*}" --show-sdk-path)
    export SDKROOT

    if [ "$language" = swift ]; then
        sh examples/apple/swift-module.sh "$scenes" "$support" "$work/$target" -target "$target"
        sh examples/apple/swift-module.sh "$studio" "$support" "$work/$target" -target "$target" -I "$scenes/c"
    else
        find "$scenes/objc" "$studio/objc" "$support/objc" -name "*.mm" | while read -r source; do
            clang++ -target "$target" -std=c++20 -fobjc-arc -Wall -Wextra -Werror -Wunguarded-availability-new -fsyntax-only -I "$scenes" -I "$scenes/cpp" -I "$scenes/objc" -I "$studio" -I "$studio/cpp" -I "$studio/objc" -I "$support/c/include" -I "$support/cpp/include" -I "$support/objc/include" "$source"
        done

        # The runtime has many small files, so a few compile at a time.
        find "$support/core" -name "*.cpp" -print0 | xargs -0 -P 3 -n 1 clang++ -target "$target" -std=c++20 -Wall -Wextra -Werror -Wunguarded-availability-new -fsyntax-only -I "$support/c/include" -I "$support/cpp/include" -I "$support/core/src"
    fi

    echo "$language compiles for $target"
done
