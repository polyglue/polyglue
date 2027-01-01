import 'dart:ffi';
import 'dart:typed_data';

import 'package:async_example/async_example.dart';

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

Future<void> rejectsWithMessage(PolyGlueStatus status, String message, Future<void> Function() operation) async {
  try {
    await operation();
  } on PolyGlueError catch (error) {
    check(error.status == status, 'Expected status $status, received ${error.status}');
    check(error.details?.message == message, 'Expected the message "$message", received ${error.details?.message}');
    return;
  }
  throw StateError('Expected PolyGlue status $status');
}

Future<void> main() async {
  final library = PolyGlueNative.library;
  final setMessages = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_messages');
  final setSensor = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_sensor');
  final finish = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_finish');
  const text = 'é\u0000💡';

  try {
    PolyGlueNative.check(setSensor());
    final sensor = ServiceRegistry.get(sensorService);
    check(sensor.count() == 1, 'Synchronous method in mixed interface changed');
    final id = BigInt.parse('18446744073709551615');
    final calibrated = await sensor.calibrate(Reading(id, 1), 2);
    check(calibrated.sensor == id && calibrated.value == 3, 'Async scalar record changed');
    await sensor.reset();

    PolyGlueNative.check(setMessages());
    await checkMessages(ServiceRegistry.get(messagesService), finish, text).timeout(const Duration(seconds: 10));
  } finally {
    await PolyGlue.close();
  }
}

Future<void> checkMessages(Messages messages, int Function() finish, String text) async {
  check(await messages.text(text) == text, 'Inline text changed');
  check(await messages.text('') == '', 'Empty text changed');

  await rejectsWithMessage(PolyGlueStatus.providerFailed, 'The message was rejected', () => messages.text('reject'));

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
  PolyGlueNative.check(finish());
  final result = await observed;
  check(result.text.value == text && result.data.join(',') == '255,0,128', 'Deferred result changed');
}
