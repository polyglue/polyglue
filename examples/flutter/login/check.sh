#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/flutter-login"}
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
uv run --locked polyglue generate --target dart --config examples/login/module.yaml --output "$work/bundle"
uv run --locked polyglue generate --target cpp --config examples/login/module.yaml --output "$work/cpp"
cmake -G Ninja -S examples/login -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/native" --parallel

if [ ! -f "$work/app/macos/Runner.xcodeproj/project.pbxproj" ]; then
    flutter create --platforms=macos --empty --no-pub --project-name polyglue_flutter_login "$work/app"
fi

mkdir -p "$work/app/hook" "$work/app/integration_test" "$work/app/native"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$repo/examples/login/login_session.dart" "$work/app/lib/"
cp "$example/hook/build.dart" "$work/app/hook/"
cp "$example/integration_test/login_test.dart" "$work/app/integration_test/"
cp "$example/macos/DebugProfile.entitlements" "$work/app/macos/Runner/"
cp "$work/native/liblogin-dart.dylib" "$work/app/native/"

cd "$work/app"
printf '%s\n' 'MACOSX_DEPLOYMENT_TARGET = 15.0' >"$work/deployment.xcconfig"
export XCODE_XCCONFIG_FILE="$work/deployment.xcconfig"
flutter pub get --enforce-lockfile
flutter analyze
flutter test -d macos integration_test/login_test.dart --no-pub --reporter expanded
