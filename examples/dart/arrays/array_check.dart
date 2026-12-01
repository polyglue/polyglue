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
  final bind = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_fixture_bind_arrays');
  final bindLists = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_fixture_bind_lists');
  final verify = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>)>('polyglue_fixture_verify_arrays');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, bind);
  final listOwner = bindings.bindNative(context, bindLists);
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
            check(error.status == PolyGlueStatus.invalidArgument, 'Out-of-range arrays must fail with invalid argument');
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
    await bindings.connectListStore(listOwner, checkLists).timeout(const Duration(seconds: 10));
  } finally {
    dartOwner.close();
    listOwner.close();
    owner.close();
    await bindings.drainCallbacks();
    context.close();
    bindings.close();
  }
  print('Dart scalar arrays and primitive lists passed');
}

Future<void> checkLists(ListStore store) async {
  final original = Uint8List.fromList([0, 255]);
  final blobs = [original, Uint8List(0), original];
  final names = ['\uFEFFe\u0301\u0000💡', '', '\uFEFFe\u0301\u0000💡'];
  final readings = [-0.0, double.infinity, double.nan, 0.1];
  final input = ListPacket(names: FieldValue(names), blobs: blobs, readings: readings);
  original.fillRange(0, original.length, 7);
  blobs.clear();
  names.clear();
  readings.clear();

  final echoed = store.lists(input);
  check(echoed == input && echoed.hashCode == input.hashCode, 'List records must preserve value equality');
  check(echoed.names.first == '\uFEFFe\u0301\u0000💡' && echoed.names.first == echoed.names.last && echoed.names[1].isEmpty, 'Text list values changed');
  check(echoed.blobs?.first[1] == 255 && echoed.blobs?[1].isEmpty == true, 'Byte list elements changed');
  check(echoed.readings!.first.isNegative && echoed.readings![1].isInfinite && echoed.readings![2].isNaN && echoed.readings![3] == 0.10000000149011612, 'Float32 list values changed');
  check(echoed.exact.join(',') == '18446744073709551615,9007199254740993', 'BigInt list values changed');
  check(echoed.signed8.join(',') == '-128,127' && echoed.signed16.join(',') == '-32768,32767' && echoed.signed32.join(',') == '-2147483648,2147483647', 'Signed list bounds changed');
  check(echoed.signed64.join(',') == '-9223372036854775808,9223372036854775807', 'Signed BigInt list bounds changed');
  check(echoed.unsigned16.join(',') == '0,65535' && echoed.unsigned32.join(',') == '0,4294967295', 'Unsigned list bounds changed');
  check(echoed.doubleValues.first.isNegative && echoed.doubleValues.last == 1.5, 'Float64 list values changed');

  try {
    echoed.blobs!.first.buffer.asUint8List()[0] = 3;
    throw StateError('The record exposed an alias to a byte list element');
  } on UnsupportedError {
    check(echoed.blobs!.first[0] == 0 && echoed.blobs!.last[0] == 0, 'Protected byte elements changed');
  }

  final defaults = store.lists(ListPacket());
  check(defaults.names.join(',') == 'first,,first' && defaults.blobs == null && defaults.selected.join(',') == 'true,false,true', 'List defaults changed');
  check(store.lists(ListPacket(blobs: [])).blobs?.isEmpty == true, 'An empty list became absent');
  check(store.numbers([255, 0, 255]).join(',') == '255,0,255', 'A numeric list lost its order or duplicates');

  try {
    store.numbers([256]);
    throw StateError('Expected a numeric range error');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument, 'Integer overflow must fail with invalid argument');
  }

  try {
    ListPacket(names: FieldValue([String.fromCharCode(0xd800)]));
    throw StateError('Expected an invalid UTF-16 list element');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument, 'An unpaired surrogate must fail with invalid argument');
  }

  final success = await store.transfer('x', input);
  check(success == Result<ListPacket, List<Uint8List>>.success(input), 'Async list arguments or results changed');
  final rejection = await store.transfer('x', null);
  final source = Uint8List.fromList([0, 255]);
  final expected = Result<ListPacket, List<Uint8List>>.failure([source, Uint8List(0)]);
  source[1] = 7;
  check(rejection == expected && rejection.hashCode == expected.hashCode, 'Result byte elements must be independent and compare structurally');
  check(Result<ListPacket, List<Uint8List>>.failure(const <Never>[]).error.isEmpty, 'An empty list must keep its result type');
}
