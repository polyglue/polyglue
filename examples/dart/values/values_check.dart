import 'dart:typed_data';

import 'package:messages/messages.dart';

import 'checking_store.dart';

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
  try {
    StoreFixture.setService();
    final store = ServiceRegistry.get(storeService);
    const text = '﻿﻿é\u0000\u{1F4A1}';
    final bytes = Uint8List.fromList([0xff, 0, 0x80]);
    final envelope = Envelope(text, true);
    final letter = Letter(bytes, envelope);
    final result = store.echo(letter);
    check(result == letter && result.hashCode == letter.hashCode && result.payload[0] == 0xff, 'A record with bytes crosses with its content');
    check(result.envelope.text == text && store.text(text) == text && store.length(text) == BigInt.from(14), 'Text preserves BOM, supplementary characters, combining marks, and embedded NUL');
    check(store.text('').isEmpty && store.binary(Uint8List(0)).isEmpty, 'Empty text and bytes round trip');
    final direct = store.binary(letter.payload);
    direct[0] = 0;
    check(letter.payload[0] == 0xff, 'Binary results are independent');
    rejects(PolyGlueStatus.invalidArgument, () => store.text(String.fromCharCode(0xd800)));
    rejects(PolyGlueStatus.invalidDescriptor, () => store.text('bad result'));

    ServiceRegistry.set(storeService, CheckingStore());
    StoreFixture.verify();
    rejects(PolyGlueStatus.invalidDescriptor, () => store.text('invalid Dart result'));
  } finally {
    await PolyGlue.close();
  }

  print('Dart text and bytes interop passed');
}
