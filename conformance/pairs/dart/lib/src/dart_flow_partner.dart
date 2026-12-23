import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_counter.dart';
import 'dart_gate.dart';
import 'dart_model_partner.dart';

/// The partner that Dart implements for async operations and streams.
final class DartFlowPartner implements FlowPartner {
  final _models = DartModelPartner();
  final _gate = DartGate();
  int _produced = 0;
  bool _running = false;
  bool _streaming = false;

  @override
  Future<int> answerCount(int value) => _later(() => value + 1);

  @override
  Future<List<String>> answerNames(List<String> value) => _later(() => _models.nextNames(value));

  @override
  Future<BuyerPage> answerPage(BuyerPage value) => _later(() => _models.nextPage(value));

  @override
  Future<String?> answerNote(String? value) => _later(() => _models.nextNote(value));

  @override
  Future<Result<String, Level>> answerOutcome(Result<String, Level> value) => _later(() => _models.nextOutcome(value));

  @override
  Future<Counter> answerCounter(String label) => _later(() => DartCounter(label, 0));

  @override
  Future<Step> answerStep(int amount) => _later(
    () =>
        (value) => value + amount,
  );

  @override
  Future<void> answerNothing() => _later(() {});

  // The isolate runs async operations on its event loop, which is another thread than the one that started this one.
  @override
  Future<int> callFromThread(Step step, int value) => _later(() => step(value));

  @override
  Future<int> answerAtOnce(int value) => Future.value(value);

  @override
  Future<int> answerWhenOpen(int value) async {
    await _gate.passed();
    return value;
  }

  @override
  void open() => _gate.open();

  @override
  Future<int> fail() => _later(() => throw StateError('The Dart partner fails'));

  @override
  Future<int> runEndlessly(CancellationToken token) async {
    _running = true;

    while (!token.isCancelled) {
      await Future<void>.delayed(const Duration(milliseconds: 1));
    }

    _running = false;
    throw const PolyGlueError(PolyGlueStatus.cancelled);
  }

  @override
  bool isRunning() => _running;

  @override
  Stream<int> streamNumbers(int count) async* {
    for (var number = 0; number < count; ++number) {
      yield number;
    }
  }

  @override
  Stream<int> streamEndlessly() {
    _produced = 0;
    _streaming = true;
    return _numbers();
  }

  @override
  bool isStreaming() => _streaming;

  @override
  int producedCount() => _produced;

  @override
  Stream<int> streamAndFail() async* {
    yield 0;
    yield 1;
    throw StateError('The Dart partner fails');
  }

  Stream<int> _numbers() async* {
    try {
      while (true) {
        yield _produced;
        ++_produced;
      }
    } finally {
      _streaming = false;
    }
  }

  static Future<T> _later<T>(T Function() work) => Future.delayed(const Duration(milliseconds: 1), work);
}
