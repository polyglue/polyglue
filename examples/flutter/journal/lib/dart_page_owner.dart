import 'package:journal_flutter/journal_flutter.dart';

/// The Dart layer of the page owner slot. It replaces the C++ and JavaScript layers.
final class DartPageOwner implements PageOwner {
  @override
  String owner() => 'dart';
}
