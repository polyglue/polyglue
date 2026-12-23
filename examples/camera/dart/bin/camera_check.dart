import 'dart:typed_data';

import 'package:camera/camera.dart';

// Dart lends native DataRef storage to the C++ grayscale as a read view, a write view and a frame field. A Uint8List enters and leaves only through an explicit copy, so every PolyGlue copy is counted.
Future<void> main() async {
  try {
    final processor = ImageProcessor.create();
    verifyFixture(processor, FrameLayout(4, 3, 12, PixelFormat.Rgb8));
    verifyFixture(processor, FrameLayout(5, 3, 17, PixelFormat.Rgb8));
    verifyFixture(processor, FrameLayout(2, 2, 12, PixelFormat.Rgba8));
    verifyFixture(processor, FrameLayout(3, 3, 13, PixelFormat.Bgra8));
    verifyInvalid(processor);
    verifyRelease(processor);
    processor.release();

    print('Dart camera passed');
  } finally {
    await PolyGlue.close();
  }
}

void verifyFixture(ImageProcessor processor, FrameLayout layout) {
  final pixels = fixture(layout);
  final expected = reference(layout, pixels);

  final inPlace = PolyGlueData.copyOf(pixels);
  final before = copies();
  processor.processInPlace(layout, inPlace);
  check(copies() == before && same(inPlace.toBytes(), expected), 'in place without a copy');

  final source = PolyGlueData.copyOf(pixels);
  final viewed = copies();
  final converted = processor.process(layout, source);
  check(copies() == viewed + 1 && same(converted.toBytes(), expected), 'one copy from a view');
  check(same(source.toBytes(), pixels), 'a read view leaves the source unchanged');

  final frame = CameraFrame(layout, PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.from(1700000000000000)), PolyGlueData.copyOf(pixels));
  final framed = copies();
  final gray = processor.grayscale(frame);
  check(copies() == framed + 1 && same(gray.data.toBytes(), expected) && gray.capturedAt == frame.capturedAt, 'one copy for a frame');
}

// A frame that does not fit its layout is rejected before C++ writes a single byte.
void verifyInvalid(ImageProcessor processor) {
  final layouts = [FrameLayout(2, 2, 5, PixelFormat.Rgb8), FrameLayout(2, 2, 8, PixelFormat.Rgba8), FrameLayout(0, 1, 3, PixelFormat.Rgb8)];

  for (final layout in layouts) {
    final owner = PolyGlueData.allocate(12);
    check(status(() => processor.processInPlace(layout, owner)) == PolyGlueStatus.invalidArgument, 'an invalid frame is rejected');
    check(owner.toBytes().every((value) => value == 0), 'an invalid frame is never written');
  }
}

// Storage accepts a write only while one reference owns it, and release() ends the sharing of a slice at once.
void verifyRelease(ImageProcessor processor) {
  final layout = FrameLayout(4, 3, 12, PixelFormat.Rgb8);
  final owner = PolyGlueData.copyOf(fixture(layout));
  final slice = owner.slice(0, 4);
  check(status(() => processor.processInPlace(layout, owner)) == PolyGlueStatus.invalidState, 'a live slice shares the storage');
  slice.release();
  slice.release();
  check(status(() => processor.processInPlace(layout, owner)) == null, 'release() ends the sharing at once');
  check(status(slice.toBytes) == PolyGlueStatus.staleHandle, 'a released reference is stale');
}

PolyGlueStatus? status(void Function() action) {
  try {
    action();
    return null;
  } on PolyGlueError catch (error) {
    return error.status;
  }
}

int copies() => PolyGlueData.copyCount().$1;

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool same(Uint8List actual, Uint8List expected) {
  if (actual.length != expected.length) {
    return false;
  }

  for (var index = 0; index < actual.length; index += 1) {
    if (actual[index] != expected[index]) {
      return false;
    }
  }

  return true;
}

Uint8List fixture(FrameLayout layout) {
  final channels = layout.format == PixelFormat.Rgb8 ? 3 : 4;
  final size = layout.stride * (layout.height - 1) + layout.width * channels;
  return Uint8List.fromList(List<int>.generate(size, (index) => (index * 37 + 11) & 0xff));
}

// An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged.
Uint8List reference(FrameLayout layout, Uint8List pixels) {
  final output = Uint8List.fromList(pixels);
  final channels = layout.format == PixelFormat.Rgb8 ? 3 : 4;
  final bgra = layout.format == PixelFormat.Bgra8;

  for (var row = 0; row < layout.height; row += 1) {
    for (var column = 0; column < layout.width; column += 1) {
      final offset = row * layout.stride + column * channels;
      final red = output[offset + (bgra ? 2 : 0)];
      final green = output[offset + 1];
      final blue = output[offset + (bgra ? 0 : 2)];
      final gray = (77 * red + 150 * green + 29 * blue + 128) >> 8;
      output[offset] = gray;
      output[offset + 1] = gray;
      output[offset + 2] = gray;
    }
  }

  return output;
}
