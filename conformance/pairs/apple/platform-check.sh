#!/bin/sh
set -eu

# Runs every ordered pair of C, C++, Objective-C and Swift on one Apple platform without Dart and writes the passed cases to a file. Simulators run a new device that the check deletes, and Mac Catalyst runs on the host.
apple=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
platform=$1
bundles=$(CDPATH='' cd -- "$2" && pwd -P)
output=$3
work="$bundles/$platform"

sh "$apple/build-hosts.sh" "$platform" "$bundles" "$work"
check="$work/native/pairs-check"

if [ "$platform" = mac-catalyst ]; then
    "$check" "$output"
    exit
fi

device=$(sh "$apple/create-simulator.sh" "$platform")
trap 'xcrun simctl delete "$device"' EXIT
xcrun simctl spawn "$device" "$check" "$output"
