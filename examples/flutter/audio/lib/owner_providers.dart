import 'dart:ffi';

/// The live providers of the process runtime and the status of reading them, as the native sample returns them by value.
final class OwnerProviders extends Struct {
  @Uint32()
  external int status;

  @Uint64()
  external int live;
}
