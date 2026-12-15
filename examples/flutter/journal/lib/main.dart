import 'package:flutter/widgets.dart';
import 'package:journal/journal.dart';
import 'package:polyglue_dart_web_example/journal_checks.dart';

/// Loads the app binary next to the page, runs the journal checks of the Dart Web sample inside Flutter and shows the result. The browser check reads the printed line.
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await PolyGlue.load();

  try {
    await verifyJournal();
  } catch (error) {
    debugPrint('Flutter Web journal failed: $error');
    rethrow;
  }

  const result = Center(child: Text('Journal checks passed'));
  runApp(const Directionality(textDirection: TextDirection.ltr, child: result));
  debugPrint('Flutter Web journal passed');
}
