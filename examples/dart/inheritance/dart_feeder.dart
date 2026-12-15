import 'package:refuge/refuge.dart';

// A plain Dart feeder, which C++ cannot cast to a night feeder.
final class DartFeeder implements Feeder {
  @override
  Future<int> feed(int grams) async => grams;
}
