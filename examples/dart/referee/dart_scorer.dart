import 'package:referee/referee.dart';

/// A Dart scorer that answers like the C++ referee, so C++ checks results that cross from Dart.
final class DartScorer implements Scorer {
  @override
  Verdict review(Verdict verdict) {
    final points = verdict.points.isSuccess ? Result<int, Denial>.success(verdict.points.value + 1) : verdict.points;
    final note = verdict.note.isSuccess ? Result<String, Failure>.success('${verdict.note.value}!') : verdict.note;
    return Verdict(points, note);
  }

  @override
  Result<int, Denial>? pick(Result<int, Denial>? score) {
    if (score == null || !score.isSuccess) {
      return score;
    }

    return Result<int, Denial>.success(score.value * 2);
  }

  @override
  List<Result<int, Denial>> tally(List<Result<int, Denial>> scores, VoidResult<Failure> done) => done.isSuccess ? scores.reversed.toList() : const [];
}
