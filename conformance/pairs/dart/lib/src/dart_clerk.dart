import 'package:conformance_pairs/conformance_pairs.dart';

/// The clerk that Dart implements.
final class DartClerk implements Clerk {
  const DartClerk(this.host, this.number);

  final String host;
  final int number;

  @override
  String name() => '$host:$number';
}
