#!/bin/sh
set -eu

# Compiles the seeded race with the flags every Swift check uses and requires strict concurrency to reject it. Region-based race checks run on SIL, so the file is lowered to SIL rather than only type-checked.
work=$1
mkdir -p "$work"

if swiftc -swift-version 6 -warnings-as-errors -parse-as-library -emit-sil -o /dev/null examples/apple/misuse/SeededRace.swift > "$work/seeded-race.log" 2>&1; then
    echo "The seeded data race compiled, so strict concurrency is not enforced" >&2
    exit 1
fi

if ! grep -q "risks causing data races" "$work/seeded-race.log"; then
    cat "$work/seeded-race.log" >&2
    echo "The seeded data race failed for a reason other than the data race check" >&2
    exit 1
fi

echo "Swift strict concurrency rejected the seeded data race"
