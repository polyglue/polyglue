import 'package:lobby/lobby.dart';

/// A Dart porter that keeps every note C++ hands it.
final class DartPorter implements Porter {
  final List<String> notes = [];

  @override
  void note(String entry) => notes.add(entry);

  /// Returns the notes since the last call.
  List<String> take() {
    final taken = List.of(notes);
    notes.clear();
    return taken;
  }
}
