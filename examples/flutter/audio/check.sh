#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/flutter-audio"}
device=${2:-macos}
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

cd "$repo"
uv run --locked polyglue generate --target dart --config examples/audio/module.yaml --output "$work/bundle"
uv run --locked polyglue generate --target swift --config examples/audio/module.yaml --output "$work/swift"
if [ "$device" = macos ]; then
    platform=macos
    deployment=15.0
    deployment_setting=MACOSX_DEPLOYMENT_TARGET
    swift_flags="-module-cache-path \"$work/swift-cache\""
    set --
else
    platform=ios
    deployment=18.0
    deployment_setting=IPHONEOS_DEPLOYMENT_TARGET
    arch=$(uname -m)
    sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
    swift_flags="-module-cache-path \"$work/swift-cache\" -sdk \"$sdk\" -target $arch-apple-ios$deployment-simulator"
    set -- -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator "-DCMAKE_OSX_ARCHITECTURES=$arch"
fi

cmake -G Ninja -S "$example/native" -B "$work/native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_SWIFT_BUNDLE="$work/swift" "-DCMAKE_Swift_FLAGS=$swift_flags" "-DCMAKE_OSX_DEPLOYMENT_TARGET=$deployment" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$work/native" --parallel

if [ ! -f "$work/app/$platform/Runner.xcodeproj/project.pbxproj" ]; then
    flutter create --platforms="$platform" --empty --no-pub --project-name polyglue_flutter_audio "$work/app"
fi

mkdir -p "$work/app/hook" "$work/app/integration_test" "$work/app/native"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$work/app/lib/"
cp "$example/hook/build.dart" "$work/app/hook/"
cp "$example/integration_test/audio_test.dart" "$work/app/integration_test/"
cp "$work/native/libplayback.dylib" "$work/app/native/"

cd "$work/app"
printf '%s = %s\n' "$deployment_setting" "$deployment" >"$work/deployment.xcconfig"
export XCODE_XCCONFIG_FILE="$work/deployment.xcconfig"
flutter pub get --enforce-lockfile
flutter analyze
flutter test -d "$device" integration_test/audio_test.dart --no-pub --reporter expanded
