import 'package:polyglue_generated_arithmetic/polyglue.dart';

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

    return Sample(Integers(signedMax, input.values.unsignedValue), input.index, !input.enabled);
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
