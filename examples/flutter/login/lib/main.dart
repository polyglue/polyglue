import 'dart:ffi';
import 'dart:io';
import 'dart:ui' show AppExitResponse;

import 'package:material_ui/material_ui.dart';

import 'login_page.dart';
import 'login_session.dart';

LoginSession openLoginSession(int port) {
  final library = DynamicLibrary.open(Platform.isAndroid ? 'liblogin-dart.so' : '@rpath/login-dart.framework/login-dart');
  return LoginSession.open(library, port);
}

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  const port = int.fromEnvironment('LOGIN_PORT');
  final login = openLoginSession(port);
  AppLifecycleListener(
    onExitRequested: () async {
      await login.close();
      return AppExitResponse.exit;
    },
  );
  runApp(MaterialApp(home: LoginPage(login: login)));
}
