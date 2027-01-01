import 'dart:ffi';

/// The struct `polyglue_token`.
final class NativeToken extends Struct {
  @Array(4)
  external Array<Uint64> words;
}
