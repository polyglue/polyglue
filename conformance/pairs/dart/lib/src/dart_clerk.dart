import 'package:conformance_pairs/conformance_pairs.dart';

/// The clerk that Dart implements.
final class DartClerk implements Clerk {
  const DartClerk(this.number);

  final int number;

  @override
  String name() => 'dart:$number';
}
