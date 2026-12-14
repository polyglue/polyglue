import 'dart:ffi';

export 'value_limits.dart';

final class PolyGlueBytesView extends Struct {
  external Pointer<Uint8> data;

  @Uint64()
  external int size;
}
