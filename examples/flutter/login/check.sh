#!/bin/sh
set -eu

example=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH='' cd -- "$example/../../.." && pwd -P)
work=${1:-"$repo/build/flutter-login"}
. "$example/../target.sh"
select_flutter_target "${2:-macos}"
mkdir -p "$work"
work=$(CDPATH='' cd -- "$work" && pwd -P)

# The Windows toolchain reads drive paths, so Git Bash paths are converted once here.
if [ "$platform" = windows ]; then
    work=$(cygpath -m "$work")
fi

cd "$repo"
uv run --locked polyglue generate --target dart --config examples/login/module.yaml --output "$work/bundle"
uv run --locked polyglue generate --target cpp --config examples/login/module.yaml --output "$work/cpp"
native="$work/native"
built="$native"
# On Apple platforms CMake builds the app binary as a framework, and the build hook hands its library to Flutter, which bundles it as auth_native.framework again.
library=auth_native.framework/auth_native
staged=libauth_native.dylib
assets="$work/app/native"
case "$platform" in
    android)
        native="$work/native-$architecture"
        built="$native"
        library=libauth_native.so
        staged=$library
        assets="$assets/$architecture"
        ;;
    linux)
        library=libauth_native.so
        staged=$library
        ;;
    windows)
        built="$native/Release"
        library=auth_native.dll
        staged=$library
        ;;
esac

configure_flutter_native_target -S examples/login -B "$native" -DPOLYGLUE_DART_BUNDLE="$work/bundle" -DPOLYGLUE_CPP_BUNDLE="$work/cpp"
cmake --build "$native" --config Release --parallel

if [ ! -d "$work/app/$platform" ]; then
    flutter create --platforms="$platform" --empty --no-pub --project-name polyglue_flutter_login "$work/app"

    if [ "$platform" = linux ]; then
        link_flutter_linux_unwinder "$work/app"
    fi
fi

if [ "$platform" = android ]; then
    align_flutter_android_ndk "$work/app"
fi

mkdir -p "$work/app/hook" "$work/app/integration_test" "$assets"
cp "$example/pubspec.yaml" "$example/pubspec.lock" "$work/app/"
cp "$example/lib/"*.dart "$repo/examples/login/login_session.dart" "$work/app/lib/"
cp "$example/hook/build.dart" "$work/app/hook/"
cp "$example/integration_test/login_test.dart" "$work/app/integration_test/"
cp "$built/$library" "$assets/$staged"

if [ "$platform" = macos ]; then
    cp "$example/macos/DebugProfile.entitlements" "$work/app/macos/Runner/"
fi
if [ "$platform" = macos ] || [ "$platform" = ios ]; then
    select_flutter_xcode_deployment "$work"
fi

cd "$work/app"
flutter pub get --enforce-lockfile
flutter analyze
run_flutter_test integration_test/login_test.dart

# A hot restart ends the isolate without closing PolyGlue, so the restarted generation must find the login slot that the previous one set already cleared. flutter run restarts desktop apps, so the check runs there.
case "$platform" in
    macos | linux | windows)
        uv run --project "$repo" --locked python "$example/restart-check.py" "$device"
        ;;
esac
