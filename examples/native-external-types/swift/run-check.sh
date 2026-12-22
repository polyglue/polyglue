#!/bin/sh
# Builds the Swift check of the external types example and runs it.
# The app's Maps module declares GeoPoint, the generated Geo module compiles with the GeoPoint adapter, which names the generated GeoPointValue, and the check links both with the C++ location service.
# Usage: run-check.sh <Swift bundle> <native build directory> <work directory>
set -eu

bundle="$1"
native="$2"
work="$3"
example=$(cd "$(dirname "$0")" && pwd)
modules="$work/modules"
mkdir -p "$modules"
common="-swift-version 6 -warnings-as-errors -package-name PolyGlue -module-cache-path $modules/cache -I $modules -I $bundle/native-abi -Xcc -I$bundle/support/c/include"

swiftc $common -parse-as-library -module-name PolyGlue -emit-module -emit-module-path "$modules/PolyGlue.swiftmodule" -emit-library -static "$bundle"/support/swift/*.swift -o "$modules/libPolyGlue.a"
swiftc -swift-version 6 -warnings-as-errors -module-cache-path "$modules/cache" -parse-as-library -module-name Maps -emit-module -emit-module-path "$modules/Maps.swiftmodule" -emit-library -static "$example"/Maps/*.swift -o "$modules/libMaps.a"
swiftc $common -parse-as-library -module-name Geo -emit-module -emit-module-path "$modules/Geo.swiftmodule" -emit-library -static "$bundle/geo.swift" "$example"/Adapters/*.swift -o "$modules/libGeo.a"
swiftc -swift-version 6 -warnings-as-errors -parse-as-library -module-cache-path "$modules/cache" -I "$modules" -I "$bundle/native-abi" -Xcc "-I$bundle/support/c/include" "$example"/Check/*.swift "$modules/libGeo.a" "$modules/libMaps.a" "$modules/libPolyGlue.a" "$native/libgeo-core.a" "$native/support/libpolyglue-runtime.a" -lc++ -o "$work/geo-swift"
"$work/geo-swift"
