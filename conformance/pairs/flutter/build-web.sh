#!/bin/sh
set -eu

# Builds the Flutter host for the web into the folder of a built site. The generated Dart packages and the site already exist.
example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
site=$(CDPATH='' cd -- "$1" && pwd -P)
# The pubspec of the app reaches the Dart host through a relative path, so the build folder is fixed.
app="$example/../../../build/flutter-pairs/app"

if [ ! -d "$app/web" ]; then
    flutter create --platforms=web --empty --no-pub --project-name pairs_flutter "$app"
fi

cp "$example/pubspec.yaml" "$example/pubspec.lock" "$app/"
cp "$example/lib/main.dart" "$app/lib/"
cp "$example/web/flutter_bootstrap.js" "$app/web/"
cd "$app"
flutter pub get --enforce-lockfile
flutter analyze
# The trial WebAssembly build of Flutter 3.50.1 fails inside the Dart compiler on an exported class, and this app compiles to JavaScript.
flutter build web --release --no-web-resources-cdn --no-wasm-dry-run
cp -R build/web "$site/flutter"
