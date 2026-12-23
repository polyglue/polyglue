# Camera and grayscale

A C program hands camera frames to a grayscale converter written in C++. Each pixel becomes `(77 * red + 150 * green + 29 * blue + 128) >> 8`. Alpha and the padding after each row stay as they are.

## Run the checks

From the repository root, with CMake and a C++20 compiler:

```sh
uv run --locked polyglue generate --config examples/polyglue.yaml --module camera --target cpp --output build/generated-camera
cmake -S examples/camera -B build/camera-check -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-camera"
cmake --build build/camera-check --parallel
ctest --test-dir build/camera-check --output-on-failure
```

The checks use known-pixel fixtures in RGB8, RGBA8 and BGRA8, with tight and padded strides and odd sizes such as 5x3, 1x1 and 1x7. Every result must match an independent C conversion byte for byte, padding included. They also count copies with `polyglue_data_copy_count`:

- `processInPlace` converts a mutable view and copies nothing.
- `process` converts a borrowed view into a new DataRef with exactly one copy of the frame.
- `grayscale` converts a frame into a new frame with exactly one copy and leaves the source frame unchanged.

A stride narrower than a row, a buffer shorter than the frame, an empty frame and an unknown pixel format are rejected with `INVALID_ARGUMENT` before any byte changes.

## Managed callers

The same fixtures and copy counts run from eight managed languages:

- [swift/CameraCheck.swift](swift/CameraCheck.swift) passes `Data` and `inout Data` views and a `PolyGlueData` frame. The `Buffers` step of `swift.yml` builds it.
- [../apple/objc/camera/camera-check.m](../apple/objc/camera/camera-check.m) passes `NSData`, `NSMutableData` and a `PolyGlueObjcData` frame. The `Buffers` step of `objective-c.yml` builds it.
- [kotlin/CameraChecks.kt](kotlin/CameraChecks.kt) passes `PolyGlueData` owners that the JNI glue lends to C++ under a scoped lease, and checks that the collector and `release()` free a slice that shares the storage. The desktop JVM job of `kotlin.yml` runs it with CheckJNI through [examples/jvm](../jvm).
- [java/polyglue/example/CameraChecks.java](java/polyglue/example/CameraChecks.java) does the same from Java. `java.yml` runs it with CheckJNI in the app binary of [examples/java](../java).
- [python/camera_checks.py](python/camera_checks.py) passes `PolyGlueData` owners from Python and checks that the collector and `release()` free a slice. `python-bindings.yml` runs it in the extension module of [examples/python](../python).
- [csharp/CameraChecks.cs](csharp/CameraChecks.cs) passes `PolyGlueData` owners from C# and checks that the collector and `Dispose()` free a slice. `csharp.yml` runs it in the app binary of [examples/csharp](../csharp).
- [dart/bin/camera_check.dart](dart/bin/camera_check.dart) passes `PolyGlueData` owners from Dart and checks that `release()` frees a slice. The `Camera` step of `dart.yml` runs it.
- [javascript/camera-check.mjs](javascript/camera-check.mjs) passes `PolyGlueData` owners from JavaScript and checks that `release()` frees a slice. The `Camera` step of `wasm.yml` runs it in Node and Chromium.

## What is not covered

- The checks use fixtures, not a camera, so they run on every host, simulator and emulator without a physical device.
- `grayscale` is synchronous, because an async operation passes a DataRef only as a direct argument or result, not inside a frame record.
- The managed languages only call these operations, because the processor is implemented in C++.
