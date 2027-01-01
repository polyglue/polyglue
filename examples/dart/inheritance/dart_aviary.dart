import 'package:refuge/refuge.dart';

// A Dart aviary is a visitor, a synchronous interface, so it answers its nickname at once and sings asynchronously.
final class DartAviary implements Aviary {
  @override
  String nickname() => 'Birdy';

  @override
  Future<String> sing() async => 'tweet';
}
