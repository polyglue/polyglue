import 'package:quotas/quotas.dart';

// Reads every public constant of examples/native-constants and proves that shared collections cannot change.
void main() {
  final exact = maxItems == 128 && alias == 128 && tiny == -128 && enabled && ratio == 0.1;
  final wide = smallest == BigInt.parse('-9223372036854775808') && largest == BigInt.parse('18446744073709551615');
  final zero = negativeZero == 0 && negativeZero.isNegative && weights[1] == 0 && weights[1].isNegative;
  final text = name == 'Olá "PolyGlue" ??=' && empty.isEmpty && labels.length == 3 && labels[0] == 'a' && labels[1].isEmpty && labels[2] == 'ç';
  final nominal = defaultLevel == Level.High && writeSharing == Sharing.Write && levels.length == 2 && levels[0] == Level.Low && levels[1] == Level.High;
  final sequences = primes.length == 4 && primes[3] == 7 && nothing.isEmpty && weights.length == 3 && weights[0] == 0.5 && weights[2] == 1e308;
  final optionals = retries == 3 && noLimit == null && greeting == 'hi' && fallback == Level.Low;
  final binary = magic.length == 4 && magic[0] == 80 && magic[2] == 0 && magic[3] == 255 && seed != null && seed!.length == 2 && seed![1] == 2;
  final frozen = rejects(() => primes[0] = 1) && rejects(() => labels.add('b')) && rejects(() => levels.clear()) && rejects(() => weights[0] = 1) && rejects(() => magic[0] = 1) && rejects(() => seed![0] = 0);

  if (!exact || !wide || !zero || !text || !nominal || !sequences || !optionals || !binary || !frozen) {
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
