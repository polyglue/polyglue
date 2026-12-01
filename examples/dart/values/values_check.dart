import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_messages/polyglue.dart';

import 'checking_store.dart';

typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _Bind = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _OwnerNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _OwnerCall = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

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

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindNative = library.lookupFunction<_BindNative, _Bind>('polyglue_fixture_bind');
  final verifyNative = library.lookupFunction<_OwnerNative, _OwnerCall>('polyglue_fixture_verify');
  final verifyInvalid = library.lookupFunction<_OwnerNative, _OwnerCall>('polyglue_fixture_reject_values');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();

  try {
    final cpp = bindings.bindNative(context, bindNative);

    try {
      check(cpp.withNativeOwner(verifyInvalid) == 0, 'The native shim rejects absent or invalid UTF-8');
      bindings.connectStore(cpp, (store) {
        const text = '\uFEFF\uFEFFe\u0301\u0000\u{1F4A1}';
        final bytes = Uint8List.fromList([0xff, 0, 0x80]);
        final header = Header(text, true);
        final packet = Packet(bytes, header);
        bytes[0] = 0;
        packet.payload[0] = 0;
        final result = store.echo(packet);
        check(result == packet && result.hashCode == packet.hashCode && result.payload[0] == 0xff, 'Records use independent byte values');
        check(result.header.text == text && store.text(text) == text && store.length(text) == BigInt.from(14), 'Text preserves BOM, supplementary characters, combining marks, and embedded NUL');
        check(store.text('').isEmpty && store.binary(Uint8List(0)).isEmpty, 'Empty text and bytes round trip');
        final direct = store.binary(packet.payload);
        direct[0] = 0;
        check(packet.payload[0] == 0xff, 'Binary results are independent');
        rejects(PolyGlueStatus.invalidArgument, () => store.text(String.fromCharCode(0xd800)));
        rejects(PolyGlueStatus.invalidDescriptor, () => store.text('bad result'));
      });
    } finally {
      cpp.close();
    }

    final dart = bindings.bindStore(context, CheckingStore());

    try {
      check(dart.withNativeOwner(verifyNative) == 0, 'C++ can call a Dart provider with direct and nested values');
      bindings.connectStore(dart, (store) => rejects(PolyGlueStatus.invalidDescriptor, () => store.text('invalid Dart result')));
    } finally {
      dart.close();
      await bindings.drainCallbacks();
    }
  } finally {
    context.close();
    bindings.close();
  }

  print('Dart text and bytes interop passed');
}
