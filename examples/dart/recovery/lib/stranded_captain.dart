import 'package:harbor/harbor.dart';

/// A captain that never boards: its constructor fails with a typed error and counts how often it ran.
final class StrandedCaptain implements Captain {
  StrandedCaptain() {
    boardings += 1;
    throw const PolyGlueError(PolyGlueStatus.invalidState, PolyGlueErrorDetails('', 'board', 'The captain missed the boat'));
  }

  static int boardings = 0;

  @override
  int rank() => 1;
}
