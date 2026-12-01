import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_async_example/polyglue.dart';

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
  final bind = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_fixture_bind');
  final bindSensor = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_fixture_bind_sensor');
  final finish = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_finish');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, bind);
  final sensorOwner = bindings.bindNative(context, bindSensor);
  const text = 'é\u0000💡';

  try {
    await bindings.connectSensor(sensorOwner, (sensor) async {
      check(sensor.count() == 1, 'Synchronous method in mixed interface changed');
      final id = BigInt.parse('18446744073709551615');
      final calibrated = await sensor.calibrate(Reading(id, 1), 2);
      check(calibrated.sensor == id && calibrated.value == 3, 'Async scalar record changed');
      await sensor.reset();
    });

    await bindings
        .connectMessages(owner, (messages) async {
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

          final cancelled = rejects(PolyGlueStatus.cancelled, () => messages.echo(Message(MessageText(text), bytes)));
          await rejects(PolyGlueStatus.drainPending, () async => context.close());
          await cancelled;
          check(finish() == 14, 'Late provider completion must be cancelled');
        })
        .timeout(const Duration(seconds: 10));
  } finally {
    sensorOwner.close();
    owner.close();
    context.close();
    bindings.close();
  }
}
