part of 'dart_bridge.dart';

typedef _JobNextNative = Uint32 Function(Pointer<DartAttachment>, Pointer<_JobView>);
typedef _JobNextDart = int Function(Pointer<DartAttachment>, Pointer<_JobView>);
typedef _JobFinishNative = Void Function(Pointer<Void>, Uint32);
typedef _JobFinishDart = void Function(Pointer<Void>, int);

/// Starts an async operation on a Dart implementation. It reads the call words before its first await and writes the result words when it completes.
typedef DartStart = Future<void> Function(int, Pointer<Uint64>, DartByteValues, Pointer<Uint64>, DartByteValues);

// What native code hands the isolate for one queued call: an async operation, or a call from another thread whose caller waits for the result.
final class _JobView extends Struct {
  external Pointer<Void> job;

  @Uint32()
  external int key;

  @Uint32()
  external int operation;

  external Pointer<Uint64> input;

  external Pointer<PolyGlueByteValues> inputValues;

  external Pointer<Uint64> output;

  external Pointer<PolyGlueByteValues> outputValues;

  external Pointer<Pointer<Void>> details;

  @Uint32()
  external int waiting;
}

// Native code may call a Dart implementation from any thread. It queues the call and wakes the isolate, which runs every queued call here on its event loop.
extension DartAsyncJobs on DartBridge {
  void _runJobs() {
    if (_closed) {
      return;
    }

    final view = _allocateBytes(sizeOf<_JobView>()).cast<_JobView>();

    try {
      while (_nextJob(_attachment, view) == 0) {
        final job = view.ref;

        if (job.waiting != 0) {
          _finishJob(job.job, _dispatch(job.key, job.operation, job.input, job.inputValues, job.output, job.outputValues, job.details));
          continue;
        }

        _startJob(job.job, job.key, job.operation, job.input, job.inputValues, job.output, job.outputValues, job.details);
      }
    } finally {
      _free(view.cast());
    }
  }

  void _startJob(Pointer<Void> job, int key, int operation, Pointer<Uint64> input, Pointer<PolyGlueByteValues> inputValues, Pointer<Uint64> output, Pointer<PolyGlueByteValues> outputValues, Pointer<Pointer<Void>> details) {
    final start = _roots[key]?.start;

    if (start == null) {
      _finishJob(job, PolyGlueStatus.staleHandle.code);
      return;
    }

    final inputBytes = DartByteValues._(this, inputValues);
    final outputBytes = DartByteValues._(this, outputValues);
    _jobs++;
    Future<void> work;

    try {
      work = start(operation, input, inputBytes, output, outputBytes);
    } catch (error, stack) {
      work = Future<void>.error(error, stack);
    }

    final outcome = work.then<int>((_) => 0, onError: (Object error) => _reportedStatus(details, error));
    outcome.then((status) {
      inputBytes._close();
      outputBytes._close();
      _jobs--;
      _finishJob(job, status);
    });
  }

  int _reportedStatus(Pointer<Pointer<Void>> details, Object error) {
    final status = _failureStatus(error);
    _reportFailure(details, status, error);
    return status;
  }

  // A Dart implementation reports a status through PolyGlueError. Any other error is a provider failure.
  int _failureStatus(Object error) {
    if (error is PolyGlueError) {
      return error.completionCode;
    }

    return error is OutOfMemoryError ? PolyGlueStatus.resourceExhausted.code : PolyGlueStatus.providerFailed.code;
  }
}
