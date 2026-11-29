import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_auth/polyglue.dart';

final class _Worker extends Opaque {}

typedef _StartNative = Uint32 Function(Uint16, Pointer<Pointer<_Worker>>);
typedef _StartDart = int Function(int, Pointer<Pointer<_Worker>>);
typedef _BindNative = Uint32 Function(Pointer<_Worker>, Pointer<PgToken>, Pointer<PgToken>);
typedef _BindDart = int Function(Pointer<_Worker>, Pointer<PgToken>, Pointer<PgToken>);
typedef _ControlNative = Void Function(Pointer<_Worker>);
typedef _ControlDart = void Function(Pointer<_Worker>);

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
  final allocate = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('pg_dart_allocate');
  final free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('pg_dart_free');
  final start = library.lookupFunction<_StartNative, _StartDart>('pg_login_start_worker');
  final bind = library.lookupFunction<_BindNative, _BindDart>('pg_login_bind');
  final drain = library.lookupFunction<_ControlNative, _ControlDart>('pg_login_drain');
  final release = library.lookupFunction<_ControlNative, _ControlDart>('pg_login_release_worker');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final workerSlot = allocate(sizeOf<IntPtr>()).cast<Pointer<_Worker>>();
  if (workerSlot == nullptr) {
    throw const PolyGlueError(10);
  }

  final timeout = const Duration(seconds: 12);
  ProviderOwner? owner;
  try {
    PolyGlueError.check(start(server.port, workerSlot));
    final worker = workerSlot.value;
    final service = bindings.bindNative(context, (control, output) => bind(worker, control, output));
    owner = service;

    await bindings.connectLoginService(service, (login) async {
      final success = login.login(email, password);
      Future<Result<Session, LoginError>>? rejected;
      try {
        await Future.any<void>([connected.future.timeout(timeout), success.then((_) => throw StateError('The login returned before the HTTP response'))]);

        rejected = login.login(email, 'wrong');
        try {
          await login.login(email, 'cannot fit');
          throw StateError('The worker should reject a third concurrent request');
        } on PolyGlueError catch (error) {
          check(error.status == 17, 'Unexpected scheduler status');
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
          check(error.status == 13, 'Expected a transport failure');
        }
      } finally {
        if (!answer.isCompleted) {
          answer.complete();
        }

        await success;
        await rejected;
      }
    });
  } finally {
    if (!answer.isCompleted) {
      answer.complete();
    }

    await server.close(force: true);
    final worker = workerSlot.value;
    try {
      if (worker != nullptr) {
        drain(worker);
      }

      owner?.close();
      context.close();
      bindings.close();
    } finally {
      if (worker != nullptr) {
        release(worker);
      }

      free(workerSlot.cast());
    }
  }
}
