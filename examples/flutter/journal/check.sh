#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
# The app's pubspec reaches the generated packages through relative paths, so the build folder is fixed.
work="$repo/build/flutter-journal-web"
mkdir -p "$work"

cd "$repo"
for module in atlas journal; do
    uv run --locked polyglue generate --target wasm --config examples/dart/web/polyglue.yaml --module "$module" --output "$work/wasm-$module"
    uv run --locked polyglue generate --target cpp --config examples/dart/web/polyglue.yaml --module "$module" --output "$work/cpp-$module"
done
for target in dart flutter; do
    uv run --locked polyglue generate --target "$target" --config examples/dart/web/polyglue.yaml
done
emcmake cmake -S examples/wasm -B "$work/native" -DPOLYGLUE_WASM_BUNDLE="$work/wasm-journal" -DPOLYGLUE_CPP_BUNDLE="$work/cpp-journal" -DPOLYGLUE_ATLAS_WASM_BUNDLE="$work/wasm-atlas" -DPOLYGLUE_ATLAS_CPP_BUNDLE="$work/cpp-atlas" -DPOLYGLUE_JOURNAL_SAMPLE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel

if [ ! -d "$work/app/web" ]; then
    flutter create --platforms=web --empty --no-pub --project-name polyglue_flutter_journal "$work/app"
fi

cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$work/app/lib/"
cp "$example/web/index.html" "$example/web/javascript-layer.mjs" "$work/app/web/"
# PolyGlue.load finds the app binary, its loader, the JavaScript module of every module and their support next to the page, and Flutter serves the web folder there.
cp "$work/native/journal_native.wasm" "$work/native/journal_native.mjs" "$work/wasm-journal/journal.mjs" "$work/wasm-atlas/atlas.mjs" "$work/app/web/"
mkdir -p "$work/app/web/support/wasm"
cp "$work/wasm-journal/support/wasm/"*.mjs "$work/app/web/support/wasm/"
cd "$work/app"
flutter pub get --enforce-lockfile
flutter analyze
# CanvasKit is served from the app folder, so the browser check needs no network.
flutter build web --release --no-web-resources-cdn
cd "$repo"
node examples/wasm/flutter-web-check.mjs "$work/app/build/web"
