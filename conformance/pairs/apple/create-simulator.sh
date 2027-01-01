#!/bin/sh
set -eu

# Creates and boots a simulator of its own for one platform with the newest installed runtime, and prints its identifier. The caller deletes it.
case "$1" in
    ios) runtime=iOS family=iPhone ;;
    tvos) runtime=tvOS family="Apple TV" ;;
    watchos) runtime=watchOS family="Apple Watch" ;;
    visionos) runtime=xrOS family="Apple Vision" ;;
    *) printf 'No simulator for %s\n' "$1" >&2; exit 2 ;;
esac

# A runtime for one model only, such as a seed of a new phone, is left out by asking for the runtime that supports the most devices of the newest version.
choice=$(xcrun simctl list runtimes available -j | jq -r --arg runtime "$runtime" --arg family "$family" '[.runtimes[] | select(.identifier | contains("SimRuntime." + $runtime + "-")) | . + {models: [.supportedDeviceTypes[] | select(.name | startswith($family))]} | select(.models | length > 0)] | sort_by((.version | split(".") | map(tonumber)), (.models | length)) | last | select(. != null) | .models[-1].identifier + " " + .identifier')

if [ -z "$choice" ]; then
    printf 'The host has no %s simulator runtime\n' "$runtime" >&2
    exit 1
fi

# The choice is a device type and a runtime, and neither identifier has a space.
# shellcheck disable=SC2086
device=$(xcrun simctl create polyglue-pairs $choice)
xcrun simctl bootstatus "$device" -b >&2
printf '%s\n' "$device"
