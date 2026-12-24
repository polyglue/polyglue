#!/bin/sh
# Generates every language of the counter, builds the app binary that takes the ones that fit its platform and imports the Python module when the platform has one.
# Usage: check.sh <work folder> [CMake arguments of the platform]
set -eu

work="$1"
shift
example="$(dirname "$0")"
mkdir -p "$work/bundles"

for language in c cpp java kotlin objc dart python csharp wasm; do
    uv run --locked polyglue generate --config "$example/../module.yaml" --target "$language" --output "$work/bundles/$language"
done

cmake -S "$example" -B "$work/build" -DPOLYGLUE_BUNDLES="$(cd "$work/bundles" && pwd)" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$work/build" --parallel

if [ -d "$work/build/python" ]; then
    PYTHONPATH="$work/bundles/python/python:$work/build/python" uv run --locked python "$example/selection-check.py"
fi
