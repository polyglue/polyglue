import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_cases.dart';

/// Compares the answers of one partner of a Dart host and records each passed case.
final class DartRecorder {
  const DartRecorder(this.host, this.provider);

  final String host;
  final String provider;

  void run<T>(List<(String, T)> table, T Function(T) next, T Function(T) echo) {
    for (final (id, value) in table) {
      require(DartCases.same(next(value), DartCases.follow(table, value)), id, 'input-output');
      require(DartCases.same(echo(value), value), id, 'round-trip');
    }
  }

  /// The status an operation fails with, or null when it succeeds.
  static PolyGlueStatus? failure(void Function() operation) {
    try {
      operation();
    } on PolyGlueError catch (error) {
      return error.status;
    }

    return null;
  }

  static Future<PolyGlueStatus?> failureOf(Future<Object?> Function() operation) async {
    try {
      await operation();
    } on PolyGlueError catch (error) {
      return error.status;
    }

    return null;
  }

  /// Waits up to ten seconds until the condition holds.
  static Future<bool> becomes(bool Function() condition) async {
    for (var attempt = 0; attempt < 10000; ++attempt) {
      if (condition()) {
        return true;
      }

      await Future<void>.delayed(const Duration(milliseconds: 1));
    }

    return false;
  }

  void require(bool condition, String id, String usage) {
    if (!condition) {
      throw StateError('$id $usage $host->$provider returned another value');
    }

    // A value without a name is only checked, because its case has one more value after it.
    if (id.isNotEmpty) {
      Roster.passed(id, usage, host, provider);
    }
  }
}
