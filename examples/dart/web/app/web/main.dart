import 'package:polyglue_dart_web_example/journal_checks.dart';
import 'package:journal/journal.dart';

/// The page serves the generated JavaScript module with the app binary next to it. JavaScript loaded it first and set its clock, so this load returns the same instance.
Future<void> main() async {
  try {
    ServiceRegistry.contains<Clock>();
    throw StateError('A call before PolyGlue.load must fail');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.notReady && error.toString().contains('module journal'), 'A call before load names its module');
  }

  await PolyGlue.load();

  try {
    await PolyGlue.load(wasm: Uri.parse('other.wasm'));
    throw StateError('Loading another binary must fail');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidState, 'Loading another binary fails with invalidState');
  }

  await verifyJournal();
  print('Dart Web journal passed');
}
