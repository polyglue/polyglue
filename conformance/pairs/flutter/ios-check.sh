#!/bin/sh
set -eu

# Runs every ordered pair of C, C++, Objective-C, Swift, Dart and Flutter in a Flutter app on a new iOS simulator and writes the passed cases to a file. The generated bundles already exist.
example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
pairs=$(CDPATH='' cd -- "$example/.." && pwd -P)
bundles=$(CDPATH='' cd -- "$1" && pwd -P)
output=$2
# The pubspec of the app reaches the Dart host through a relative path, so the build folder is fixed.
app="$pairs/../../build/flutter-pairs/app"
work="$bundles/ios"

sh "$pairs/apple/build-hosts.sh" ios "$bundles" "$work"

if [ ! -d "$app/ios" ]; then
    flutter create --platforms=ios --org conformance.pairs --empty --no-pub --project-name pairs_flutter "$app"
fi

cp "$example/pubspec.yaml" "$example/pubspec.lock" "$app/"
cp "$example/lib/"*.dart "$app/lib/"
printf 'IPHONEOS_DEPLOYMENT_TARGET = 18.0\n' >"$app/../ios.xcconfig"
(cd "$app" && flutter pub get --enforce-lockfile && flutter analyze && XCODE_XCCONFIG_FILE="$app/../ios.xcconfig" flutter build ios --simulator --debug)

device=$(sh "$pairs/apple/create-simulator.sh" ios)
trap 'xcrun simctl delete "$device"' EXIT
xcrun simctl install "$device" "$app/build/ios/iphonesimulator/Runner.app"
log="$work/app.log"
# An app of the simulator reads the files of the host, so Dart finds the app binary in the build folder as it does on the desktop. The launch ends with the app and does not report its result.
SIMCTL_CHILD_DYLD_FRAMEWORK_PATH="$work/native/lib" xcrun simctl launch --console-pty "$device" conformance.pairs.pairsFlutter | tee "$log"
grep -qF 'Ordered pairs of c, cpp, objc, swift, dart, flutter passed' "$log"
cp "$(xcrun simctl get_app_container "$device" conformance.pairs.pairsFlutter data)/tmp/pairs.txt" "$output"
