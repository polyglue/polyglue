import 'dart:ffi';
import 'dart:typed_data';

import 'package:messages/messages.dart';

import 'checking_store.dart';

typedef _ServiceNative = Uint32 Function();
typedef _ServiceCall = int Function();
typedef _AttachedNative = Uint32 Function(Pointer<DartAttachment>);
typedef _AttachedCall = int Function(Pointer<DartAttachment>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

void rejects(PolyGlueStatus status, void Function() operation) {
  try {
    operation();
  } on PolyGlueError catch (error) {
    check(error.status == status, 'Expected status $status, received ${error.status}');
    return;
  }

  throw StateError('Expected PolyGlue status $status');
}

Future<void> main() async {
  final library = PolyGlue.library;
  final setNative = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_set_native');
  final verifyNative = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_verify');
  final verifyInvalid = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_reject_values');

  try {
    check(setNative() == 0, 'C++ sets the store service');
    check(verifyInvalid(PolyGlue.attachment) == 0, 'The native shim rejects absent or invalid UTF-8');

    final store = ServiceRegistry.get<Store>();
    const text = '﻿﻿é\u0000\u{1F4A1}';
    final bytes = Uint8List.fromList([0xff, 0, 0x80]);
    final envelope = Envelope(text, true);
    final letter = Letter(bytes, envelope);
    bytes[0] = 0;
    letter.payload[0] = 0;
    final result = store.echo(letter);
    check(result == letter && result.hashCode == letter.hashCode && result.payload[0] == 0xff, 'Records use independent byte values');
    check(result.envelope.text == text && store.text(text) == text && store.length(text) == BigInt.from(14), 'Text preserves BOM, supplementary characters, combining marks, and embedded NUL');
    check(store.text('').isEmpty && store.binary(Uint8List(0)).isEmpty, 'Empty text and bytes round trip');
    final direct = store.binary(letter.payload);
    direct[0] = 0;
    check(letter.payload[0] == 0xff, 'Binary results are independent');
    rejects(PolyGlueStatus.invalidArgument, () => store.text(String.fromCharCode(0xd800)));
    rejects(PolyGlueStatus.invalidDescriptor, () => store.text('bad result'));

    ServiceRegistry.set<Store>(CheckingStore());
    check(verifyNative(PolyGlue.attachment) == 0, 'C++ can call a Dart provider with direct and nested values');
    rejects(PolyGlueStatus.invalidDescriptor, () => store.text('invalid Dart result'));
  } finally {
    await PolyGlue.close();
  }

  print('Dart text and bytes interop passed');
}
