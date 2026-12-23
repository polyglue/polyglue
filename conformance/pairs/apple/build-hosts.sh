#!/bin/sh
set -eu

# Builds the app binary and the Swift host of the pairs for one Apple platform without a desktop: ios, tvos, watchos, visionos or mac-catalyst. The generated bundles already exist.
pairs=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd -P)
platform=$1
bundles=$(CDPATH='' cd -- "$2" && pwd -P)
work=$3
architecture=$(uname -m)

case "$platform" in
    ios) system=iOS sdk=iphonesimulator deployment=18.0 triple="$architecture-apple-ios18.0-simulator" ;;
    tvos) system=tvOS sdk=appletvsimulator deployment=18.0 triple="$architecture-apple-tvos18.0-simulator" ;;
    watchos) system=watchOS sdk=watchsimulator deployment=11.0 triple="$architecture-apple-watchos11.0-simulator" ;;
    visionos) system=visionOS sdk=xrsimulator deployment=2.0 triple="$architecture-apple-xros2.0-simulator" ;;
    mac-catalyst) system='' sdk=macosx deployment='' triple="$architecture-apple-ios18.0-macabi" ;;
    *) printf 'Unknown Apple platform %s\n' "$platform" >&2; exit 2 ;;
esac

sdk_path=$(xcrun --sdk "$sdk" --show-sdk-path)

# Mac Catalyst has no CMake system name, so every language compiles and links for its target on the macOS SDK.
if [ -z "$system" ]; then
    flags="-target $triple"
    set -- -DPAIRS_CATALYST=ON "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" "-DCMAKE_OBJC_FLAGS=$flags" "-DCMAKE_OBJCXX_FLAGS=$flags" "-DCMAKE_EXE_LINKER_FLAGS=$flags" "-DCMAKE_SHARED_LINKER_FLAGS=$flags"
else
    set -- "-DCMAKE_SYSTEM_NAME=$system" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment"
fi

cmake -S "$pairs/native" -B "$work/native" -DPOLYGLUE_BUNDLES="$bundles" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_SYSROOT=$sdk_path" "-DCMAKE_OSX_ARCHITECTURES=$architecture" "$@"
cmake --build "$work/native" --parallel
rm -rf "$work/swift"
swift build --package-path "$pairs/swift" --scratch-path "$work/swift" --configuration release --triple "$triple" --sdk "$sdk_path" -Xswiftc -warnings-as-errors -Xlinker "-L$work/native/lib"
# SwiftPM names the folder of its products after the platform, and for Mac Catalyst it reports another one, so the new build is searched for the library and not its debug symbols.
find "$work/swift" -type f -name libPairsHost.dylib -not -path '*.dSYM/*' -exec cp {} "$work/native/lib/" \;
test -f "$work/native/lib/libPairsHost.dylib"
