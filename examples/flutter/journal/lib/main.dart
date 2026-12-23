import 'package:flutter/widgets.dart';
import 'package:journal_flutter/journal_flutter.dart';
import 'package:polyglue_dart_web_example/journal_checks.dart';

import 'owner_layers.dart';

/// Loads the app binary next to the page, runs the journal checks of the Dart Web sample and the three-layer owner checks inside Flutter and shows the result. The browser check reads the printed line.
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await PolyGlue.load();

  try {
    await verifyJournal();
    OwnerLayers.verify();
  } catch (error) {
    debugPrint('Flutter Web journal failed: $error');
    rethrow;
  }

  const result = Center(child: Text('Journal checks passed'));
  runApp(const Directionality(textDirection: TextDirection.ltr, child: result));
  debugPrint('Flutter Web journal passed');
}
