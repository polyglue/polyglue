#!/usr/bin/env bash
# Builds the C, C++, Objective-C and Swift checks for one Apple platform and runs them where the host can.
# Simulator platforms run on a booted simulator when the host has a runtime for them, and report build-only otherwise.
# Mac Catalyst runs on the host. The evidence kind is written to "$work/kind".
set -euo pipefail

platform="$1"
work="$2"
arch=$(uname -m)

case "$platform" in
ipados)
    system=iOS sdk=iphonesimulator triple="$arch-apple-ios18.0-simulator" deployment=18.0 runtime=iOS device=iPad
    ;;
tvos)
    system=tvOS sdk=appletvsimulator triple="$arch-apple-tvos18.0-simulator" deployment=18.0 runtime=tvOS device="Apple TV"
    ;;
watchos)
    system=watchOS sdk=watchsimulator triple="$arch-apple-watchos11.0-simulator" deployment=11.0 runtime=watchOS device="Apple Watch"
    ;;
visionos)
    system=visionOS sdk=xrsimulator triple="$arch-apple-xros2.0-simulator" deployment=2.0 runtime=xrOS device="Apple Vision"
    ;;
catalyst)
    system="" sdk=macosx triple="$arch-apple-ios18.0-macabi" deployment="" runtime="" device=""
    ;;
*)
    echo "Unknown Apple platform: $platform" >&2
    exit 2
    ;;
esac

mkdir -p "$work"
uv run --locked polyglue generate --target cpp --config examples/native/module.yaml --output "$work/native-cpp"
uv run --locked polyglue generate --target objc --config examples/apple/objc/optional/module.yaml --output "$work/objc"
uv run --locked polyglue generate --target cpp --config examples/apple/objc/optional/module.yaml --output "$work/objc-cpp"

sdk_path=$(xcrun --sdk "$sdk" --show-sdk-path)
export SDKROOT="$sdk_path"

# Mac Catalyst has no CMake system name, so every language compiles and links for the macabi target on the macOS SDK.
if [ -z "$system" ]; then
    flags="-target $triple"
    platform_args=(-DCMAKE_OSX_ARCHITECTURES="$arch" "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" "-DCMAKE_OBJC_FLAGS=$flags" "-DCMAKE_OBJCXX_FLAGS=$flags" "-DCMAKE_EXE_LINKER_FLAGS=$flags")
else
    platform_args=(-DCMAKE_SYSTEM_NAME="$system" -DCMAKE_OSX_SYSROOT="$sdk" -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET="$deployment")
fi

cmake -S examples/native -B "$work/native" -DPOLYGLUE_GENERATED_DIR="$work/native-cpp" -DPOLYGLUE_CPP_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release "${platform_args[@]}"
cmake --build "$work/native" --parallel
cmake -S examples/apple/objc -B "$work/objc-native" -DPOLYGLUE_OBJC_BUNDLE="$work/objc" -DPOLYGLUE_CPP_BUNDLE="$work/objc-cpp" -DPOLYGLUE_OPTIONAL_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release "${platform_args[@]}"
cmake --build "$work/objc-native" --parallel
swiftc -sdk "$sdk_path" -target "$triple" -parse-as-library -swift-version 6 -warnings-as-errors -module-cache-path "$work/swift-cache" -I "$work/objc/objc" -I examples/apple/objc/optional -Xcc "-I$work/objc/support/objc/include" -Xcc "-I$work/objc/support/c/include" examples/apple/objc/optional/ImportedOptionalCheck.swift "$work/objc-native/libobjc-bindings.a" "$work/objc-native/libcpp-fixture.a" "$work/objc-native/support/libpolyglue-runtime.a" -framework Foundation -lc++ -o "$work/imported"

# A simulator executable is a bundle, and a Mac Catalyst executable is a plain binary.
binary() {
    local directory="$1" name="$2"

    if [ -x "$directory/$name.app/$name" ]; then
        printf '%s\n' "$directory/$name.app/$name"
    else
        printf '%s\n' "$directory/$name"
    fi
}

checks=("$(binary "$work/native" calculator-c)" "$(binary "$work/native" calculator-cpp)" "$(binary "$work/objc-native" objc-check)" "$work/imported")

if [ -z "$system" ]; then
    for check in "${checks[@]}"; do
        "$check"
    done

    echo host >"$work/kind"
    echo "$platform checks passed on the host"
    exit 0
fi

udid=$(xcrun simctl list devices available -j | jq -r --arg runtime ".$runtime-" --arg device "$device" 'first(.devices | to_entries[] | select(.key | contains($runtime)) | .value[] | select(.isAvailable and (.name | startswith($device))) | .udid) // empty')

if [ -z "$udid" ]; then
    echo build-only >"$work/kind"
    echo "$platform checks built, but the host has no $runtime simulator, so they did not run"
    exit 0
fi

xcrun simctl boot "$udid" || true
trap 'xcrun simctl shutdown "$udid" || true' EXIT
xcrun simctl bootstatus "$udid" -b

for check in "${checks[@]}"; do
    xcrun simctl spawn "$udid" "$check"
done

echo simulator >"$work/kind"
echo "$platform checks passed on the simulator"
