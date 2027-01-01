import 'package:pedometer/pedometer.dart';

import 'dart_stride.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// With the native integer profile, int64 is a Dart int at its full range and uint64 stays an exact BigInt.
Future<void> main() async {
  try {
    final pedometer = Pedometer.create();
    const beyondDouble = 9007199254740993;

    check(pedometer.add(beyondDouble) == beyondDouble, 'An int64 above 2^53 crosses exactly');
    check(pedometer.lowest() == -9223372036854775808, 'The lowest int64 arrives as a Dart int');
    check(pedometer.serial() == BigInt.parse('18446744073709551615'), 'The highest uint64 stays an exact BigInt');
    check(pedometer.total([1, 4611686018427387904, -2]) == 4611686018427387903, 'A list of int64 crosses as List<int>');
    check(pedometer.best([3, 9223372036854775807, -1]) == 9223372036854775807 && pedometer.best(const []) == null, 'An optional int64 is int?');
    final today = pedometer.today();
    check(today.steps == 9223372036854775807 && today.serial == BigInt.parse('18446744073709551614'), 'A record keeps its int and BigInt fields');
    check(pedometer.measure(DartStride(), beyondDouble) == beyondDouble + 1, 'C++ calls a Dart implementation with an exact int');
    PolyGlue.release(pedometer);

    print('Dart native integers passed');
  } finally {
    await PolyGlue.close();
  }
}
