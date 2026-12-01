import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_async_example/polyglue_generated_async_example.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> rejects(PolyGlueStatus status, Future<void> Function() operation) async {
  try {
    await operation();
  } on PolyGlueError catch (error) {
    check(error.status == status, 'Expected status $status, received ${error.status}');
    return;
  }
  throw StateError('Expected PolyGlue status $status');
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final setMessages = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_messages');
  final setSensor = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_sensor');
  final finish = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_finish');
  final bindings = NativeBindings.attach(library);
  final services = bindings.services;
  const text = 'é\u0000💡';

  try {
    PolyGlueError.check(setSensor());
    final sensor = services.get<Sensor>();
    check(sensor.count() == 1, 'Synchronous method in mixed interface changed');
    final id = BigInt.parse('18446744073709551615');
    final calibrated = await sensor.calibrate(Reading(id, 1), 2);
    check(calibrated.sensor == id && calibrated.value == 3, 'Async scalar record changed');
    await sensor.reset();

    PolyGlueError.check(setMessages());
    await checkMessages(services.get<Messages>(), bindings, finish, text).timeout(const Duration(seconds: 10));
  } finally {
    await services.close();
    bindings.close();
  }
}

Future<void> checkMessages(Messages messages, NativeBindings bindings, int Function() finish, String text) async {
  check(await messages.text(text) == text, 'Inline text changed');
  check(await messages.text('') == '', 'Empty text changed');

  await rejects(PolyGlueStatus.providerFailed, () => messages.text('reject'));

  final bytes = Uint8List.fromList([255, 0, 128]);
  final pending = messages.echo(Message(MessageText(text), bytes));
  var completed = false;
  final observed = pending.then((value) {
    completed = true;
    return value;
  });
  bytes[0] = 0;
  await Future<void>.delayed(Duration.zero);
  check(!completed, 'Deferred call should not have completed');
  PolyGlueError.check(finish());
  final result = await observed;
  check(result.text.value == text && result.data.join(',') == '255,0,128', 'Deferred result changed');
  await rejects(PolyGlueStatus.drainPending, () async => bindings.close());
}
