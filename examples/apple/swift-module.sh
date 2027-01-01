#!/bin/sh
# Compiles the generated Swift of one module into a static Swift module, after the PolyGlue support module it shares with every other module.
# The module name comes from the module map of the C headers, so it always matches targets.swift.module.
# Usage: swift-module.sh <generated folder> <support folder> <modules directory> [extra swiftc arguments...]
set -eu

generated="$1"
swift="$generated/swift"
support="$2"
modules="$3"
shift 3
module=$(sed -n 's/^module \(.*\)C {$/\1/p' "$generated/c/module.modulemap")
mkdir -p "$modules"
common="-swift-version 6 -warnings-as-errors -package-name PolyGlue -module-cache-path $modules/cache -I $modules -I $generated/c -I $support/c/include"

if [ ! -f "$modules/libPolyGlue.a" ]; then
    swiftc $common "$@" -parse-as-library -module-name PolyGlue -emit-module -emit-module-path "$modules/PolyGlue.swiftmodule" -emit-library -static "$support"/swift/*.swift "$support"/swift/internal/*.swift -o "$modules/libPolyGlue.a"
fi

# A module whose IDL names Swift classes declares them in a C file the app links as an object, as SwiftPM and Xcode link package targets, so its load-time declarations are never dropped.
# The C file is built for the same target as the Swift sources, and SDKROOT names the SDK, so the extra swiftc arguments only pass their -target on.
if [ -d "$swift/implementations" ]; then
    target=""
    previous=""

    for argument in "$@"; do
        if [ "$previous" = "-target" ]; then
            target="-target $argument"
        fi

        previous="$argument"
    done

    clang $target -std=c11 -Wall -Wextra -Werror -c -I "$support/c/include" "$swift"/implementations/*.c -o "$modules/$module-implementations.o"
fi

sources=$(find "$swift" -name "*.swift" -not -path "*/implementations/*")
swiftc $common "$@" -parse-as-library -module-name "$module" -emit-module -emit-module-path "$modules/$module.swiftmodule" -emit-library -static $sources -o "$modules/lib$module.a"
