import 'dart:js_interop';
import 'dart:js_interop_unsafe';

import 'package:polyglue_dart_web_example/journal_checks.dart';
import 'package:polyglue_generated_journal/polyglue_generated_journal.dart';

/// The page loads the WASM core and the JavaScript bindings first and publishes them as `polyglueJournal`, then runs this program.
Future<void> main() async {
  final host = globalContext.getProperty<JSObject>('polyglueJournal'.toJS);
  final bindings = NativeBindings.attach(host);

  try {
    await verifyJournal(bindings);
  } finally {
    await bindings.drainCallbacks();
    bindings.close();
  }

  print('Dart Web journal passed');
}
