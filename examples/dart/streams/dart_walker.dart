import 'dart:typed_data';

import 'package:kennel/kennel.dart';

/// A Dart walker whose streams C++ reads: counted steps, walks with text and lists, a failure and an endless stream that records when C++ cancels it.
final class DartWalker implements Walker {
  DartWalker(this.badges);

  /// C++ tags that Dart received earlier and now streams back as references.
  final List<Tag> badges;
  bool endlessStopped = false;
  bool oversizedStopped = false;

  /// The photos the last frames stream sent, which the checks write once C++ dropped every item.
  List<PolyGlueData> streamedPhotos = [];

  @override
  Stream<BigInt> steps(int count) async* {
    for (var step = 1; step <= count; ++step) {
      yield BigInt.from(step);
    }
  }

  @override
  Stream<Walk> routes() => Stream<Walk>.fromIterable([
    Walk('rex', 10, ['park', 'lake']),
    Walk('bo', 5, const []),
  ]);

  @override
  Stream<int> failing() async* {
    yield 1;
    throw const PolyGlueError(PolyGlueStatus.invalidState, PolyGlueErrorDetails('', '', 'The walker tripped'));
  }

  @override
  Stream<int> oversized() async* {
    try {
      yield 1 << 40;
    } finally {
      oversizedStopped = true;
    }
  }

  @override
  Stream<BigInt> endless() async* {
    var value = 0;

    try {
      while (true) {
        value += 1;
        yield BigInt.from(value);
      }
    } finally {
      endlessStopped = true;
    }
  }

  @override
  Stream<Tag> tags() => Stream<Tag>.fromIterable(badges);

  @override
  Stream<Frame> frames() async* {
    streamedPhotos = [
      PolyGlueData.copyOf(Uint8List.fromList([1, 2])),
      PolyGlueData.copyOf(Uint8List.fromList([3, 4, 5])),
    ];

    for (final (index, photo) in streamedPhotos.indexed) {
      yield Frame('frame $index', photo);
    }
  }

  @override
  Stream<PolyGlueData> photos() async* {
    yield PolyGlueData.copyOf(Uint8List.fromList([7, 8]));
    yield PolyGlueData.allocate(3);
  }
}
