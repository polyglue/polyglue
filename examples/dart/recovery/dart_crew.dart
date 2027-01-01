import 'dart:async';

import 'package:harbor/harbor.dart';

/// A Dart crew whose work succeeds, fails in different ways or never ends.
final class DartCrew implements Crew {
  DartCrew([this.failure]);

  static const succeeding = 0;
  static const failing = 1;
  static const endless = 2;

  final Object? failure;

  @override
  Future<int> work(int task) async {
    if (task == failing) {
      throw failure!;
    }

    if (task == endless) {
      await Completer<void>().future;
    }

    return 7;
  }
}
