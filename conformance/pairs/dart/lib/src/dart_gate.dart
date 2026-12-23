import 'dart:async';
import 'dart:collection';

/// Lets one waiter pass for every time it opens, also when it opens first.
final class DartGate {
  final _waiting = Queue<Completer<void>>();
  int _permits = 0;

  Future<void> passed() async {
    if (_permits > 0) {
      --_permits;
      return;
    }

    final waiter = Completer<void>();
    _waiting.add(waiter);
    await waiter.future;
  }

  void open() {
    if (_waiting.isEmpty) {
      ++_permits;
      return;
    }

    _waiting.removeFirst().complete();
  }
}
