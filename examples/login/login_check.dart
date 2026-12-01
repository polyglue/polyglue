import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_auth/polyglue_generated_auth.dart';
import 'package:polyglue_login_example/login_session.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main(List<String> args) async {
  const email = 'u+sé💡@example.org';
  const password = 'test&=🔑';
  const userId = 'session-é💡';
  final connected = Completer<void>();
  final answer = Completer<void>();
  final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
  server.listen((request) async {
    if (request.method != 'POST' || request.uri.path != '/login') {
      request.response.statusCode = HttpStatus.notFound;
    } else {
      final form = Uri.splitQueryString(await utf8.decoder.bind(request).join());

      if (form['email'] == email && form['password'] == password) {
        connected.complete();
        await answer.future;
        request.response.headers.contentType = ContentType.text;
        request.response.write(userId);
      } else if (form['password'] == 'unavailable') {
        request.response.statusCode = HttpStatus.serviceUnavailable;
      } else {
        request.response.statusCode = HttpStatus.unauthorized;
      }
    }

    await request.response.close();
  });

  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final timeout = const Duration(seconds: 12);
  LoginSession? session;
  try {
    final login = LoginSession.open(library, server.port);
    session = login;
    final success = login.login(email, password);
    Future<Result<Session, LoginError>>? rejected;
    try {
      await Future.any<void>([connected.future.timeout(timeout), success.then((_) => throw StateError('The login returned before the HTTP response'))]);

      rejected = login.login(email, 'wrong');
      try {
        await login.login(email, 'cannot fit');
        throw StateError('The worker should reject a third concurrent request');
      } on PolyGlueError catch (error) {
        check(error.status == PolyGlueStatus.schedulerRejected, 'Unexpected scheduler status');
      }

      answer.complete();
      final accepted = await success;
      final invalid = await rejected;
      final offline = await login.login(email, 'unavailable');
      check(accepted.isSuccess && accepted.value.userId == userId, 'The HTTP response changed at the boundary');
      check(!invalid.isSuccess && invalid.error == LoginError.InvalidCredentials, 'HTTP 401 should indicate invalid credentials');
      check(!offline.isSuccess && offline.error == LoginError.Unavailable, 'HTTP 503 should indicate API unavailability');

      await server.close(force: true);
      try {
        await login.login(email, 'server closed');
        throw StateError('Expected the invocation to fail');
      } on PolyGlueError catch (error) {
        check(error.status == PolyGlueStatus.providerFailed, 'Expected a transport failure');
      }
    } finally {
      if (!answer.isCompleted) {
        answer.complete();
      }

      await success;
      await rejected;
    }
  } finally {
    if (!answer.isCompleted) {
      answer.complete();
    }

    await server.close(force: true);
    await session?.close();
  }
}
