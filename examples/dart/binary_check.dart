import 'package:arithmetic/arithmetic.dart';

// The library search path holds an app binary built for another ABI, or none at all. The first call fails with the expected status, and every later call fails the same way because the support never opens the binary again.
Future<void> main(List<String> arguments) async {
  final expected = PolyGlueStatus.values.byName(arguments.single);

  try {
    await PolyGlue.load();
    throw StateError('Opened an app binary that must fail with $expected');
  } on PolyGlueError catch (error) {
    if (error.status != expected) {
      throw StateError('Expected $expected, received $error');
    }

    if (expected == PolyGlueStatus.missingBinary && !error.toString().contains('arithmetic_native')) {
      throw StateError('A missing binary names its file: $error');
    }
  }

  try {
    ServiceRegistry.contains<Probe>();
    throw StateError('A call after a failed load must fail');
  } on PolyGlueError catch (error) {
    if (error.status != expected) {
      throw StateError('A later call repeats the recorded failure, received $error');
    }
  }

  print('Dart app binary rejection passed: ${expected.name}');
}
