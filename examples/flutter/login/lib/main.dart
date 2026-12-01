import 'dart:ffi';
import 'dart:io';
import 'dart:ui' show AppExitResponse;

import 'package:material_ui/material_ui.dart';

import 'login_page.dart';
import 'login_session.dart';

// Flutter bundles the native library next to the app: in lib/ on Linux, beside the executable on Windows and as a framework on Apple platforms.
String _libraryPath() {
  final directory = File(Platform.resolvedExecutable).parent.path;

  if (Platform.isAndroid) {
    return 'liblogin-dart.so';
  }

  if (Platform.isLinux) {
    return '$directory/lib/liblogin-dart.so';
  }

  if (Platform.isWindows) {
    return '$directory\\login-dart.dll';
  }

  return '@rpath/login-dart.framework/login-dart';
}

LoginSession openLoginSession(int port) {
  final library = DynamicLibrary.open(_libraryPath());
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
