import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:isolate';

import 'package:blocking/blocking.dart';

/// Calls the blocking client from a worker isolate with its own client while a timer keeps a heartbeat on the main isolate's event loop. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the event loop never waited on the request.
/// Isolates share the VM's thread pool, so the worker may run on a thread that ran the main isolate before. The check therefore compares the threads inside the worker only.
Future<void> main(List<String> arguments) async {
  final url = 'http://127.0.0.1:${arguments.single}/delay';
  var heartbeats = 0;
  final heartbeat = Timer.periodic(const Duration(milliseconds: 10), (_) => heartbeats += 1);

  final (before, status, body, thread, after) = await Isolate.run(() async {
    final client = BlockingHttpClient.create();

    try {
      final before = NativeThread.current();
      final reply = client.requestBlocking(url);
      return (before, reply.status, utf8.decode(reply.body), reply.thread, NativeThread.current());
    } finally {
      PolyGlue.release(client);
      await PolyGlue.close();
    }
  });

  heartbeat.cancel();
  final sameThread = thread == before && after == before;

  if (status != 200 || body != 'late' || !sameThread || heartbeats < 3) {
    stderr.writeln('Dart blocking worker failed: $status, $heartbeats heartbeats, same thread $sameThread');
    exit(1);
  }

  final client = BlockingHttpClient.create();

  try {
    client.requestBlocking('http://127.0.0.1:1/delay');
    stderr.writeln('Dart blocking worker failed: a refused connection returned');
    exit(1);
  } on PolyGlueError catch (error) {
    if (error.status != PolyGlueStatus.providerFailed || error.details?.message != 'The connection was refused') {
      stderr.writeln('Dart blocking worker failed: $error');
      exit(1);
    }
  } finally {
    PolyGlue.release(client);
    await PolyGlue.close();
  }

  print('Dart blocking worker passed');
}
