import 'package:kennel/kennel.dart';

/// A Dart walker whose streams C++ reads: counted steps, walks with text and lists, a failure and an endless stream that records when C++ cancels it.
final class DartWalker implements Walker {
  bool endlessStopped = false;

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
    throw const PolyGlueError(PolyGlueStatus.invalidState);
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
}
