import 'dart:ffi';

final class PgBytesView extends Struct {
  external Pointer<Uint8> data;

  @Uint64()
  external int size;
}
