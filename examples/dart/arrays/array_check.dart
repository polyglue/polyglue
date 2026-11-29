import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_arrays/polyglue.dart';

import 'array_provider.dart';

void check(bool condition, String message) {
  if (!condition) throw StateError(message);
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bind = library.lookupFunction<Uint32 Function(Pointer<PgToken>, Pointer<PgToken>), int Function(Pointer<PgToken>, Pointer<PgToken>)>('pg_fixture_bind_arrays');
  final verify = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PgToken>), int Function(Pointer<DartAttachment>, Pointer<PgToken>)>('pg_fixture_verify_arrays');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, bind);
  final dartOwner = bindings.bindSyncStore(context, ArrayProvider());

  try {
    await bindings
        .connectStore(owner, (store) async {
          final defaults = store.echo(Packet('x'));
          check(defaults.enabled.join(',') == 'true,false' && defaults.samples == null, 'Record default or null changed');
          final raw = Float32List.fromList([-0.0, double.infinity, double.nan]);
          final packet = Packet('x', samples: raw);
          raw[0] = 42;
          final received = store.echo(packet);
          final values = received.samples!;
          check(received == packet && received.hashCode == packet.hashCode, 'Record structural comparison changed');
          check(received != Packet('x', samples: Float32List.fromList([0.0, double.infinity, double.nan])), 'Signed zero must remain distinct');
          check(values[0].isNegative && values[1].isInfinite && values[2].isNaN, 'Floating-point values or the record snapshot changed');
          try {
            values.buffer.asFloat32List()[0] = 5;
            throw StateError('The record exposed a writable alias');
          } on UnsupportedError {
            check(values[0].isNegative, 'The record snapshot changed');
          }
          check(store.echo(Packet('x', samples: Float32List(0))).samples?.isEmpty == true, 'An empty array became absent');

          final exact = [BigInt.parse('18446744073709551615'), BigInt.parse('9007199254740993')];
          check(store.wide(exact).join(',') == exact.join(','), 'Unsigned 64-bit precision changed');
          try {
            store.wide([BigInt.from(-1)]);
            throw StateError('Expected an invalid argument');
          } on PolyGlueError catch (error) {
            check(error.status == 1, 'Out-of-range arrays must fail with invalid argument');
          }

          final good = store.inspect(values);
          final bad = store.inspect(null);
          check(good == Result<Float32List, List<bool>>.success(values), 'Success array changed');
          check(bad == Result<Float32List, List<bool>>.failure([true, false]), 'Business error array changed');
          final pending = store.measure('x', Float64List.fromList([-0.0, double.minPositive, double.infinity, double.nan]));
          final measured = await pending;
          check(measured[0].isNegative && measured[1] == double.minPositive && measured[2].isInfinite && measured[3].isNaN, 'Async array changed');
        })
        .timeout(const Duration(seconds: 10));
    dartOwner.withNativeOwner((attachment, token) => PolyGlueError.check(verify(attachment, token)));
    final defaults = ArrayDefaults();
    check(defaults.signedValues.join(',') == '-9223372036854775808,9223372036854775807', 'Signed 64-bit array defaults changed');
    check(defaults.unsignedValues?.single == BigInt.parse('18446744073709551615'), 'Unsigned 64-bit array default changed');
    check(ArrayDefaults(unsignedValues: const FieldValue<List<BigInt>?>(null)).unsignedValues == null, 'Explicit absence must override the default');
  } finally {
    dartOwner.close();
    owner.close();
    await bindings.drainCallbacks();
    context.close();
    bindings.close();
  }
  print('Dart scalar arrays passed');
}
