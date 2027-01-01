import 'package:referee/referee.dart';

import 'dart_scorer.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// Dart calls the C++ referee with results inside a record, an optional and a list, and as parameters, and C++ calls a Dart scorer the same way.
Future<void> main() async {
  try {
    final referee = Referee.create();
    final reviewed = referee.review(Verdict(Result<int, Denial>.success(41), Result<String, Failure>.failure(Failure(3, 'late'))));
    check(reviewed.points == Result<int, Denial>.success(42) && !reviewed.note.isSuccess && reviewed.note.error.detail == 'late', 'The reviewed verdict differs');

    final noted = referee.review(Verdict(Result<int, Denial>.failure(Denial.locked), Result<String, Failure>.success('fine')));
    check(noted.points == Result<int, Denial>.failure(Denial.locked) && noted.note.value == 'fine!', 'The noted verdict differs');

    check(referee.pick(Result<int, Denial>.success(21)) == Result<int, Denial>.success(42), 'A picked score must double');
    check(referee.pick(null) == null && referee.pick(Result<int, Denial>.failure(Denial.expired)) == Result<int, Denial>.failure(Denial.expired), 'An absent or failed score passes through');

    final tallied = referee.tally([Result<int, Denial>.success(1), Result<int, Denial>.failure(Denial.locked)], const VoidResult<Failure>.success());
    check(tallied.length == 2 && tallied[0] == Result<int, Denial>.failure(Denial.locked) && tallied[1] == Result<int, Denial>.success(1), 'Tallied scores differ');
    check(referee.tally([Result<int, Denial>.success(1)], VoidResult<Failure>.failure(Failure(9, 'stop'))).isEmpty, 'An unfinished tally must be empty');

    check(referee.consult(DartScorer()) == 8, 'C++ must accept the Dart scorer');
    PolyGlue.release(referee);

    print('Dart results inside values passed');
  } finally {
    await PolyGlue.close();
  }
}
