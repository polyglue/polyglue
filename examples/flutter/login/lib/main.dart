import 'dart:ffi';
import 'dart:ui' show AppExitResponse;

import 'package:material_ui/material_ui.dart';

import 'login_page.dart';
import 'login_session.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  const port = int.fromEnvironment('LOGIN_PORT');
  final library = DynamicLibrary.open('@rpath/login-dart.framework/login-dart');
  final login = LoginSession.open(library, port);
  AppLifecycleListener(
    onExitRequested: () async {
      await login.close();
      return AppExitResponse.exit;
    },
  );
  runApp(MaterialApp(home: LoginPage(login: login)));
}
