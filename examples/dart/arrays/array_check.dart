import 'dart:ffi';
import 'dart:typed_data';

import 'package:arrays/arrays.dart';

import 'array_provider.dart';

void check(bool condition, String message) {
  if (!condition) throw StateError(message);
}

Future<void> main() async {
  final library = PolyGlueNative.library;
  final setArrays = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_arrays');
  final setLists = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_fixture_set_lists');
  final verify = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>), int Function(Pointer<DartAttachment>)>('polyglue_fixture_verify_arrays');

  try {
    PolyGlueNative.check(setArrays());
    await checkStore(ServiceRegistry.get(storeService)).timeout(const Duration(seconds: 10));

    ServiceRegistry.set(syncStoreService, ArrayProvider());
    PolyGlueNative.check(verify(PolyGlueNative.attachment));
    final defaults = ArrayDefaults();
    check(defaults.signedValues.join(',') == '-9223372036854775808,9223372036854775807', 'Signed 64-bit array defaults changed');
    check(defaults.unsignedValues?.single == BigInt.parse('18446744073709551615'), 'Unsigned 64-bit array default changed');
    check(ArrayDefaults(unsignedValues: const FieldValue<List<BigInt>?>(null)).unsignedValues == null, 'Explicit absence must override the default');

    PolyGlueNative.check(setLists());
    await checkLists(ServiceRegistry.get(listStoreService)).timeout(const Duration(seconds: 10));
  } finally {
    await PolyGlue.close();
  }
  print('Dart scalar arrays and primitive lists passed');
}

Future<void> checkStore(Store store) async {
  final defaults = store.echo(Recording('x'));
  check(defaults.enabled.join(',') == 'true,false' && defaults.samples == null, 'Record default or null changed');
  final recording = Recording('x', samples: Float32List.fromList([-0.0, double.infinity, double.nan]));
  final received = store.echo(recording);
  final values = received.samples!;
  check(received == recording && received.hashCode == recording.hashCode, 'Record structural comparison changed');
  check(received != Recording('x', samples: Float32List.fromList([0.0, double.infinity, double.nan])), 'Signed zero must remain distinct');
  check(values[0].isNegative && values[1].isInfinite && values[2].isNaN, 'Floating-point values changed');
  check(store.echo(Recording('x', samples: Float32List(0))).samples?.isEmpty == true, 'An empty array became absent');

  final exact = [BigInt.parse('18446744073709551615'), BigInt.parse('9007199254740993')];
  check(store.wide(exact).join(',') == exact.join(','), 'Unsigned 64-bit precision changed');
  try {
    store.wide([BigInt.from(-1)]);
    throw StateError('Expected a range error');
  } on RangeError catch (error) {
    check(error.message.contains('64-bit'), 'Out-of-range arrays must fail with the range');
  }

  final good = store.inspect(values);
  final bad = store.inspect(null);
  check(good == Result<Float32List, List<bool>>.success(values), 'Success array changed');
  check(bad == Result<Float32List, List<bool>>.failure([true, false]), 'Business error array changed');
  final pending = store.measure('x', Float64List.fromList([-0.0, double.minPositive, double.infinity, double.nan]));
  final measured = await pending;
  check(measured[0].isNegative && measured[1] == double.minPositive && measured[2].isInfinite && measured[3].isNaN, 'Async array changed');
}

Future<void> checkLists(ListStore store) async {
  final original = Uint8List.fromList([0, 255]);
  final blobs = [original, Uint8List(0), original];
  final names = ['\uFEFFe\u0301\u0000💡', '', '\uFEFFe\u0301\u0000💡'];
  // A float32 has fewer digits than a double, so the nearest value comes back.
  final nearest = Float32List.fromList([0.1]).single;
  final readings = [-0.0, double.infinity, double.nan, nearest];
  final input = ListRecording(names: names, blobs: blobs, readings: readings);

  final echoed = store.lists(input);
  check(echoed == input && echoed.hashCode == input.hashCode, 'List records must preserve value equality');
  check(echoed.names.first == '\uFEFFe\u0301\u0000💡' && echoed.names.first == echoed.names.last && echoed.names[1].isEmpty, 'Text list values changed');
  check(echoed.blobs?.first[1] == 255 && echoed.blobs?[1].isEmpty == true, 'Byte list elements changed');
  check(echoed.readings!.first.isNegative && echoed.readings![1].isInfinite && echoed.readings![2].isNaN && echoed.readings![3] == nearest && store.lists(ListRecording(readings: [0.1])).readings!.single == nearest, 'Float32 list values changed');
  check(echoed.exact.join(',') == '18446744073709551615,9007199254740993', 'BigInt list values changed');
  check(echoed.signed8.join(',') == '-128,127' && echoed.signed16.join(',') == '-32768,32767' && echoed.signed32.join(',') == '-2147483648,2147483647', 'Signed list bounds changed');
  check(echoed.signed64.join(',') == '-9223372036854775808,9223372036854775807', 'Signed BigInt list bounds changed');
  check(echoed.unsigned16.join(',') == '0,65535' && echoed.unsigned32.join(',') == '0,4294967295', 'Unsigned list bounds changed');
  check(echoed.doubleValues.first.isNegative && echoed.doubleValues.last == 1.5, 'Float64 list values changed');

  try {
    echoed.names.clear();
    throw StateError('A received list changed');
  } on UnsupportedError {
    check(echoed.names.length == 3, 'A received list is read-only');
  }

  final defaults = store.lists(ListRecording());
  check(defaults.names.join(',') == 'first,,first' && defaults.blobs == null && defaults.selected.join(',') == 'true,false,true', 'List defaults changed');
  check(store.lists(ListRecording(blobs: [])).blobs?.isEmpty == true, 'An empty list became absent');
  check(store.numbers([255, 0, 255]).join(',') == '255,0,255', 'A numeric list lost its order or duplicates');

  try {
    store.numbers([256]);
    throw StateError('Expected a numeric range error');
  } on RangeError catch (error) {
    check(error.invalidValue == 256, 'Integer overflow must fail with the value');
  }

  try {
    store.lists(ListRecording(names: [String.fromCharCode(0xd800)]));
    throw StateError('Expected an invalid UTF-16 list element');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.invalidArgument, 'An unpaired surrogate must fail with invalid argument');
  }

  final success = await store.transfer('x', input);
  check(success == Result<ListRecording, List<Uint8List>>.success(input), 'Async list arguments or results changed');
  final rejection = await store.transfer('x', null);
  final source = Uint8List.fromList([0, 255]);
  final expected = Result<ListRecording, List<Uint8List>>.failure([source, Uint8List(0)]);
  check(rejection == expected && rejection.hashCode == expected.hashCode, 'Result byte elements must compare structurally');
  check(Result<ListRecording, List<Uint8List>>.failure(const <Never>[]).error.isEmpty, 'An empty list must keep its result type');
}
