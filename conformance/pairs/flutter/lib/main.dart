import 'package:flutter/widgets.dart';

import 'native_pairs.dart' if (dart.library.js_interop) 'web_pairs.dart';

/// Flutter as one host of the process or page, inside a running app.
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(
    const Directionality(
      textDirection: TextDirection.ltr,
      child: Center(child: Text('Flutter pairs')),
    ),
  );
  await runPairs();
}
