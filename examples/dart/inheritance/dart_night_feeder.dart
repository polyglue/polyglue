import 'package:refuge/refuge.dart';

// A Dart night feeder. Stored in the feeder slot, it still binds as a night feeder, so C++ casts it down and the feeding it inherits reaches it.
final class DartNightFeeder implements NightFeeder {
  @override
  Future<int> feed(int grams) async => grams * 3;

  @override
  Future<Dog?> adopt(List<Dog> dogs) async => dogs.isEmpty ? null : dogs.first;

  @override
  Future<String> lamp() async => 'lit';

  @override
  int shift() => 2;
}
