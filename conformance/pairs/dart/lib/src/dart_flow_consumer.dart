import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_model_equality.dart';
import 'dart_model_partner.dart';
import 'dart_recorder.dart';

/// Awaits the operations and reads the streams of a partner from Dart and records each passed case.
final class DartFlowConsumer {
  DartFlowConsumer(this.partner, this.recorder);

  static const _isWeb = bool.fromEnvironment('dart.library.js_interop');

  final FlowPartner partner;
  final DartRecorder recorder;

  Future<void> verify() async {
    await _verifyCategories();

    // A page has one thread, so no other thread can call the callback.
    if (!_isWeb) {
      await _verifyThread();
    }

    await _verifyCompletion();
    await _verifyCancellation();
    await _verifyEnds();
    await _verifyDemand();
  }

  Future<void> _verifyCategories() async {
    final rules = DartModelPartner();
    const names = ['a', 'b'];
    final page = BuyerPage([Buyer('a', Level.low)], 41);
    final outcome = Result<String, Level>.success('fine');
    final values = await partner.answerCount(5) == 6 && DartModelEquality.same(await partner.answerNames(names), rules.nextNames(names)) && await partner.answerPage(page) == rules.nextPage(page);
    final wrapped = await partner.answerNote(null) == 'found' && await partner.answerNote('found') == null && await partner.answerOutcome(outcome) == rules.nextOutcome(outcome);
    final counter = await partner.answerCounter('late');
    final step = await partner.answerStep(30);
    final references = counter.add(6) == 6 && step(3) == 33;
    await partner.answerNothing();
    _requireAsync(values && wrapped && references, 'every-return-category');
  }

  // A call from another thread waits for the event loop of this isolate, so it cannot arrive before the first await.
  Future<void> _verifyThread() async {
    var calls = 0;
    final answer = partner.callFromThread((value) {
      ++calls;
      return value + 10;
    }, 8);
    final early = calls;
    recorder.require(await answer == 18 && early == 0 && calls == 1, 'callbacks.callback.thread-affinity', 'callback-and-stream');
  }

  Future<void> _verifyCompletion() async {
    _requireAsync(await partner.answerAtOnce(7) == 7, 'inline-completion');
    var early = false;
    final delayed = partner.answerWhenOpen(8).whenComplete(() => early = true);
    await Future<void>.delayed(const Duration(milliseconds: 20));
    final waited = !early;
    partner.open();
    _requireAsync(waited && await delayed == 8, 'delayed-completion');
    _requireAsync(await DartRecorder.failureOf(partner.fail) == PolyGlueStatus.providerFailed, 'error');
  }

  // A Dart future cannot be cancelled, so the token ends the operation for the caller and the provider.
  Future<void> _verifyCancellation() async {
    final source = CancellationSource();
    final endless = DartRecorder.failureOf(() => partner.runEndlessly(source.token()));
    final started = await DartRecorder.becomes(partner.isRunning);
    source.cancel();
    _requireAsync(started && await endless == PolyGlueStatus.cancelled && await DartRecorder.becomes(() => !partner.isRunning()), 'cancellation');
  }

  Future<void> _verifyEnds() async {
    final numbers = await partner.streamNumbers(100).toList();
    _requireStream(DartModelEquality.same(numbers, List.generate(100, (index) => index)), 'ordering');
    final items = <int>[];
    final status = await DartRecorder.failureOf(() => partner.streamAndFail().forEach(items.add));
    _requireStream(DartModelEquality.same(items, [0, 1].take(items.length).toList()) && status == PolyGlueStatus.providerFailed, 'terminal-state');
  }

  // The loop asks for one number at a time, so the partner can be at most two numbers ahead of a slow reader. In a page JavaScript asks for the first 16 numbers at once.
  Future<void> _verifyDemand() async {
    final items = <int>[];
    var close = true;
    var streamed = false;

    await for (final item in partner.streamEndlessly()) {
      items.add(item);
      await Future<void>.delayed(const Duration(milliseconds: 30));
      close = close && partner.producedCount() <= (_isWeb ? 16 : items.length) + 2;
      streamed = partner.isStreaming();

      if (items.length == 6) {
        break;
      }
    }

    _requireStream(close, 'backpressure');
    _requireStream(DartModelEquality.same(items, [0, 1, 2, 3, 4, 5]), 'slow-consumer');
    _requireStream(streamed && await DartRecorder.becomes(() => !partner.isStreaming()), 'cancellation');
  }

  void _requireAsync(bool condition, String name) => recorder.require(condition, 'async.async.$name', 'async');

  void _requireStream(bool condition, String name) => recorder.require(condition, 'streams.stream.$name', 'callback-and-stream');
}
