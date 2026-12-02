#!/bin/sh
# Compiles one generated Swift bundle into a static Swift module, after the PolyGlue support module it shares with every other bundle.
# The module name comes from the bundle, whose C header is native-abi/<module>NativeABI.h, so it always matches targets.swift.module. Besides Package.swift, the bundle holds one Swift source, named after the IDL module.
# Usage: swift-module.sh <bundle> <modules directory> [extra swiftc arguments...]
set -eu

bundle="$1"
modules="$2"
shift 2
header=$(ls "$bundle"/native-abi/*.h)
module=$(basename "$header" NativeABI.h)
source=$(find "$bundle" -maxdepth 1 -name "*.swift" ! -name Package.swift)
mkdir -p "$modules"
common="-swift-version 6 -warnings-as-errors -package-name PolyGlue -module-cache-path $modules/cache -I $modules -I $bundle/native-abi -Xcc -I$bundle/support/c/include"

if [ ! -f "$modules/libPolyGlue.a" ]; then
    swiftc $common "$@" -parse-as-library -module-name PolyGlue -emit-module -emit-module-path "$modules/PolyGlue.swiftmodule" -emit-library -static "$bundle/support/swift/"*.swift -o "$modules/libPolyGlue.a"
fi

# A bundle whose IDL names Swift classes declares them in a C file the app links as an object, as SwiftPM and Xcode link package targets, so its load-time declarations are never dropped.
# The C file is built for the same target as the Swift sources, and SDKROOT names the SDK, so the extra swiftc arguments only pass their -target on.
if [ -d "$bundle/implementations" ]; then
    target=""
    previous=""

    for argument in "$@"; do
        if [ "$previous" = "-target" ]; then
            target="-target $argument"
        fi

        previous="$argument"
    done

    clang $target -std=c11 -Wall -Wextra -Werror -c -I "$bundle/native-abi" -I "$bundle/support/c/include" "$bundle"/implementations/*.c -o "$modules/$module-implementations.o"
fi

swiftc $common "$@" -parse-as-library -module-name "$module" -emit-module -emit-module-path "$modules/$module.swiftmodule" -emit-library -static "$source" -o "$modules/lib$module.a"
