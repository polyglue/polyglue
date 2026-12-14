import 'package:pedometer/pedometer.dart';

/// A Dart stride that C++ calls with a signed 64-bit int.
final class DartStride implements Stride {
  @override
  int length(int meters) => meters + 1;
}
