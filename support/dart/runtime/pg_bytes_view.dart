import 'dart:ffi';

const maxValueBytes = 64 * 1024 * 1024;

final class PgBytesView extends Struct {
  external Pointer<Uint8> data;

  @Uint64()
  external int size;
}
