import 'package:flutter/widgets.dart';
import 'package:pairs_host/web_host.dart';

/// Flutter as one host of the page. It runs the Dart host under its own name, inside a running app.
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(
    const Directionality(
      textDirection: TextDirection.ltr,
      child: Center(child: Text('Flutter pairs')),
    ),
  );
  await WebHost.offer('flutter');
}
