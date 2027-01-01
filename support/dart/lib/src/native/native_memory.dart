import 'dart:convert';
import 'dart:ffi';
import 'dart:typed_data';

import '../polyglue_error.dart';
import '../polyglue_status.dart';
import 'native_functions.dart';
import 'native_view.dart';

/// Native memory that Dart allocates for a call or a ticket, filled with zeros.
final class NativeMemory {
  const NativeMemory(this._functions);

  final NativeFunctions _functions;

  Pointer<Void> allocate(int size) {
    final memory = _functions.allocate(size);
    return memory == nullptr ? throw const PolyGlueError(PolyGlueStatus.resourceExhausted) : memory;
  }

  void free(Pointer<Void> memory) => _functions.free(memory);

  /// Memory for the time of [use].
  R using<R>(int size, R Function(Pointer<Void> memory) use) {
    final memory = allocate(size);

    try {
      return use(memory);
    } finally {
      free(memory);
    }
  }

  /// A copy of [bytes] for the time of [use].
  R lending<R>(Uint8List bytes, R Function(Pointer<Uint8> data) use) => using(bytes.length + 1, (memory) {
    final data = memory.cast<Uint8>();
    data.asTypedList(bytes.length).setAll(0, bytes);
    return use(data);
  });

  /// A view of [bytes] for the time of [use].
  R viewing<R>(Uint8List bytes, R Function(NativeView view) use) => using(sizeOf<NativeView>() + bytes.length, (memory) {
    final view = memory.cast<NativeView>();
    final data = (view + 1).cast<Uint8>();
    data.asTypedList(bytes.length).setAll(0, bytes);
    view.ref.address = data.address;
    view.ref.size = bytes.length;
    return use(view.ref);
  });

  R texting<R>(String text, R Function(NativeView view) use) => viewing(utf8.encode(text), use);
}
