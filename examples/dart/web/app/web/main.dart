import 'package:polyglue_dart_web_example/journal_checks.dart';
import 'package:polyglue_generated_journal/polyglue_generated_journal.dart';

/// The page loads the WASM core and the JavaScript bindings first and publishes them as `polyglueJournal`, then runs this program.
Future<void> main() async {
  final bindings = NativeBindings.open('polyglueJournal');

  try {
    await verifyJournal(bindings);
  } finally {
    await bindings.drainCallbacks();
    bindings.close();
  }

  print('Dart Web journal passed');
}
