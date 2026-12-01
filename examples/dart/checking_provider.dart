import 'package:polyglue_generated_arithmetic/polyglue_generated_arithmetic.dart';

final class CheckingProvider implements Probe {
  CheckingProvider(this.signedMin, this.signedMax, this.unsignedMax, this.highBit);

  final BigInt signedMin;
  final BigInt signedMax;
  final BigInt unsignedMax;
  final BigInt highBit;
  int resets = 0;

  @override
  Sample echo(Sample input) {
    if (input.values.signedValue != signedMin || input.values.unsignedValue != unsignedMax) {
      throw StateError('The Dart provider received incorrect values');
    }

    if (!input.ratio.isNegative || input.ratio != 0 || input.precision != double.infinity) {
      throw StateError('The provider lost floating-point classification');
    }
    return Sample(Integers(signedMax, input.values.unsignedValue), input.index, !input.enabled, 1.401298464324817e-45, double.nan);
  }

  @override
  BigInt select(BigInt value) {
    if (value != highBit) {
      throw StateError('The Dart provider lost the unsigned high bit');
    }

    return unsignedMax;
  }

  @override
  void reset() {
    resets++;
  }
}
