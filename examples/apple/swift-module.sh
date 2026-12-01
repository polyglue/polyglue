#!/bin/sh
# Compiles one generated Swift bundle into a static Swift module, after the PolyGlue support module it shares with every other bundle.
# Usage: swift-module.sh <bundle> <module name> <modules directory> [extra swiftc arguments...]
set -eu

bundle="$1"
module="$2"
modules="$3"
shift 3
mkdir -p "$modules"
common="-swift-version 6 -warnings-as-errors -package-name PolyGlue -module-cache-path $modules/cache -I $modules -I $bundle/native-abi -Xcc -I$bundle/support/c/include"

if [ ! -f "$modules/libPolyGlue.a" ]; then
    swiftc $common "$@" -parse-as-library -module-name PolyGlue -emit-module -emit-module-path "$modules/PolyGlue.swiftmodule" -emit-library -static "$bundle/support/swift/"*.swift -o "$modules/libPolyGlue.a"
fi

swiftc $common "$@" -parse-as-library -module-name "$module" -emit-module -emit-module-path "$modules/$module.swiftmodule" -emit-library -static "$bundle/polyglue-native.swift" -o "$modules/lib$module.a"
