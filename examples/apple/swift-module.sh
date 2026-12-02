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

swiftc $common "$@" -parse-as-library -module-name "$module" -emit-module -emit-module-path "$modules/$module.swiftmodule" -emit-library -static "$source" -o "$modules/lib$module.a"
