import 'package:auth_flutter/auth_flutter.dart';
import 'package:flutter/widgets.dart';

import 'restart_login_service.dart';

// Each generation waits for the login slot to be empty, reports how long that took and sets its own Dart service. A hot restart ends the isolate without closing PolyGlue, so the next generation must find the slot cleared.
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await PolyGlue.load();
  final waited = Stopwatch()..start();

  while (ServiceRegistry.contains<LoginService>()) {
    if (waited.elapsed > const Duration(seconds: 10)) {
      debugPrint('PolyGlue hot restart failed: the previous generation left its login service in the slot');
      return;
    }

    await Future<void>.delayed(const Duration(milliseconds: 10));
  }

  final emptyAfter = waited.elapsedMilliseconds;
  ServiceRegistry.set<LoginService>(RestartLoginService());
  final result = await ServiceRegistry.get<LoginService>().login('ada@example.com', 'secret');

  if (result.isSuccess || result.error != LoginError.unavailable) {
    debugPrint('PolyGlue hot restart failed: the Dart login service did not answer');
    return;
  }

  debugPrint('PolyGlue hot restart generation ready after $emptyAfter ms');
  runApp(const SizedBox.shrink());
}
