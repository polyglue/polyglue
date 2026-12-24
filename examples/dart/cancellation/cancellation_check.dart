import 'package:clinic/clinic.dart';

import 'dart_nurse.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main() async {
  try {
    final clinic = Clinic.create();
    final source = CancellationSource();
    final token = source.token();

    // C++ reads the token during the call.
    check(!token.isCancelled && clinic.checkup('rex', token) == 'checked rex', 'A checkup sees a live token');

    // An async call that finishes at once ignores its token.
    check(await clinic.treat('rex', token).timeout(const Duration(seconds: 10)) == 'treated rex', 'A quick treatment finishes');

    // Cancelling while an async call waits ends it with cancelled, even though C++ still holds its completion.
    final slow = clinic.treat('slow', token);
    check(clinic.waiting(), 'The slow treatment waits');
    source.cancel();
    source.cancel();

    try {
      await slow.timeout(const Duration(seconds: 10));
      throw StateError('Expected the slow treatment to be cancelled');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.cancelled, 'Cancelling ends the slow treatment');
    }

    clinic.drop();
    check(token.isCancelled, 'The token observes the cancelled source');

    // A call with a token that is already cancelled never enters the implementation.
    try {
      clinic.checkup('rex', token);
      throw StateError('Expected a cancelled checkup to fail');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.cancelled, 'A cancelled token stops the checkup');
    }

    try {
      await clinic.treat('slow', token).timeout(const Duration(seconds: 10));
      throw StateError('Expected a cancelled treatment to fail');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.cancelled && !clinic.waiting(), 'A cancelled token stops the treatment before it enters C++');
    }

    // Releasing a source never cancels, and its tokens keep observing it.
    final other = CancellationSource();
    final kept = other.token();
    other.release();
    other.release();
    check(!kept.isCancelled && clinic.checkup('max', kept) == 'checked max', 'A released source does not cancel');

    try {
      other.cancel();
      throw StateError('Expected a released source to be stale');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A released source is stale');
    }

    kept.release();

    try {
      clinic.checkup('max', kept);
      throw StateError('Expected a released token to be stale');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.staleHandle, 'A released token is stale');
    }

    // A Dart implementation keeps the tokens C++ lends and sees C++ cancel them after the call.
    final nurse = DartNurse();
    check(clinic.consult(nurse) == 'triaged rex', 'A Dart implementation reads the token C++ lends');
    check(await clinic.page(nurse).timeout(const Duration(seconds: 10)) == 'watching max', 'An async Dart implementation reads the token C++ lends');
    check(nurse.kept.length == 2 && nurse.kept.every((kept) => kept.isCancelled), 'A Dart implementation keeps observing its tokens after C++ cancels them');

    for (final kept in nurse.kept) {
      kept.release();
    }

    // Cancelling runs the native observers on this thread, and one of them calls the Dart nurse before cancel returns.
    final alarm = CancellationSource();
    clinic.warn(nurse, alarm.token());
    alarm.cancel();
    check(clinic.warned() == 'triaged bob', 'Native code calls Dart while Dart cancels');

    token.release();
    source.release();
    print('Dart cancellation passed');
  } finally {
    await PolyGlue.close();
  }
}
