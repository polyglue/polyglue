import 'package:polyglue_generated_limits/polyglue_generated_limits.dart';

// Reads every public constant of examples/native-constants and proves that shared collections cannot change.
void main() {
  final exact = maxItems == 128 && alias == 128 && tiny == -128 && enabled && ratio == 0.1;
  final wide = smallest == BigInt.parse('-9223372036854775808') && largest == BigInt.parse('18446744073709551615');
  final zero = negativeZero == 0 && negativeZero.isNegative && weights[1] == 0 && weights[1].isNegative;
  final text = name == 'Olá "PolyGlue" ??=' && empty.isEmpty && labels.length == 3 && labels[0] == 'a' && labels[1].isEmpty && labels[2] == 'ç';
  final nominal = defaultLevel == Level.High && writeAccess == Access.Write && levels.length == 2 && levels[0] == Level.Low && levels[1] == Level.High;
  final sequences = primes.length == 4 && primes[3] == 7 && nothing.isEmpty && weights.length == 3 && weights[0] == 0.5 && weights[2] == 1e308;
  final frozen = rejects(() => primes[0] = 1) && rejects(() => labels.add('b')) && rejects(() => levels.clear()) && rejects(() => weights[0] = 1);

  if (!exact || !wide || !zero || !text || !nominal || !sequences || !frozen) {
    throw StateError('A Dart constant is wrong or mutable');
  }

  print('Dart constants passed');
}

bool rejects(void Function() change) {
  try {
    change();
    return false;
  } on UnsupportedError {
    return true;
  }
}
