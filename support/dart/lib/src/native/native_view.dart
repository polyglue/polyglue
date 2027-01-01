import 'dart:ffi';
import 'dart:typed_data';

/// The struct `polyglue_bytes_view`, whose size starts at byte 8 on every architecture. A 32-bit one leaves the upper half of the address unset.
final class NativeView extends Struct {
  @Uint64()
  external int address;

  @Uint64()
  external int size;

  /// The bytes themselves, which are valid as long as their owner.
  Uint8List get bytes => size == 0 ? Uint8List(0) : Pointer<Uint8>.fromAddress(address.toUnsigned(8 * sizeOf<Pointer<Void>>())).asTypedList(size);
}
