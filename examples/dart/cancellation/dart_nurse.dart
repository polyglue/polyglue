import 'package:clinic/clinic.dart';

/// A Dart nurse that answers with what its token says and keeps every token it receives.
final class DartNurse implements Nurse {
  final List<CancellationToken> kept = [];

  @override
  String triage(String name, CancellationToken cancellation) {
    kept.add(cancellation);
    return cancellation.isCancelled ? 'late $name' : 'triaged $name';
  }

  @override
  Future<String> watch(String name, CancellationToken cancellation) async {
    kept.add(cancellation);
    await Future<void>.delayed(Duration.zero);
    return cancellation.isCancelled ? 'late $name' : 'watching $name';
  }
}
