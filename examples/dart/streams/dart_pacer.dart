import 'package:kennel/kennel.dart';

/// A Dart pacer whose async operation returns a stream once its start finishes.
final class DartPacer implements Pacer {
  @override
  Future<Stream<BigInt>> laps(int count) async {
    await Future<void>.delayed(Duration.zero);
    return Stream<BigInt>.fromIterable([for (var lap = 1; lap <= count; ++lap) BigInt.from(lap)]);
  }
}
