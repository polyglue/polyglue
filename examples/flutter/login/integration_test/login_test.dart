import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:material_ui/material_ui.dart';
import 'package:polyglue_flutter_login/login_page.dart';
import 'package:polyglue_flutter_login/main.dart' show openLoginSession;

const _email = 'name+é@example.org';
const _password = 'sample&=🔑';

Future<void> _submit(WidgetTester tester, String password) async {
  final field = find.byKey(const Key('password'));
  await tester.enterText(field, password);
  await tester.pump();
  expect(tester.widget<TextField>(field).controller!.text, password);
  await tester.tap(find.text('Sign in'));
  await tester.pump();
}

Future<void> _expectStatus(WidgetTester tester, String message) async {
  final deadline = Stopwatch()..start();
  while (find.text(message).evaluate().isEmpty && deadline.elapsed < const Duration(seconds: 6)) {
    await tester.pump();
    await Future<void>.delayed(const Duration(milliseconds: 20));
  }
  expect(find.text(message), findsOneWidget);
}

void main() {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  setUpAll(() => binding.platformDispatcher.semanticsEnabledTestValue = true);
  tearDownAll(binding.platformDispatcher.clearSemanticsEnabledTestValue);

  testWidgets('Flutter signs in through the C++ HTTP provider', (tester) async {
    tester.testTextInput.register();
    addTearDown(tester.testTextInput.unregister);
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    addTearDown(() => server.close(force: true));
    final requestReceived = Completer<void>();
    final releaseResponse = Completer<void>();
    final requests = <Map<String, String>>[];
    server.listen((request) async {
      if (request.method != 'POST' || request.uri.path != '/login') {
        request.response.statusCode = HttpStatus.notFound;
      } else {
        final form = Uri.splitQueryString(await utf8.decoder.bind(request).join());
        requests.add(form);
        if (form['email'] == _email && form['password'] == _password) {
          if (!requestReceived.isCompleted) {
            requestReceived.complete();
          }
          await releaseResponse.future;
          request.response.write('demo-é');
        } else if (form['password'] == 'unavailable') {
          request.response.statusCode = HttpStatus.serviceUnavailable;
        } else {
          request.response.statusCode = HttpStatus.unauthorized;
        }
      }

      await request.response.close();
    });

    final login = openLoginSession(server.port);
    addTearDown(() async {
      if (!releaseResponse.isCompleted) {
        releaseResponse.complete();
      }
      await login.close();
    });

    await tester.pumpWidget(MaterialApp(home: LoginPage(login: login)));
    await tester.enterText(find.byKey(const Key('email')), _email);
    await _submit(tester, _password);
    await requestReceived.future.timeout(const Duration(seconds: 4));
    expect(find.text('Signing in…'), findsOneWidget);
    final button = tester.widget<FilledButton>(find.widgetWithText(FilledButton, 'Sign in'));
    expect(button.onPressed, isNull);
    releaseResponse.complete();
    await _expectStatus(tester, 'Signed in as demo-é');

    await _submit(tester, 'wrong');
    await _expectStatus(tester, 'Invalid credentials');
    await _submit(tester, 'unavailable');
    await _expectStatus(tester, 'Service unavailable');
    expect(requests.map((form) => form['email']), everyElement(_email));
    expect(requests.map((form) => form['password']), [_password, 'wrong', 'unavailable']);

    await server.close(force: true);
    await _submit(tester, 'offline');
    await _expectStatus(tester, 'Sign-in request failed');
    await tester.pumpWidget(const SizedBox.shrink());
  });
}
