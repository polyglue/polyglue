import 'dart:ffi';

import 'native_token.dart';
import 'native_view.dart';

/// The struct `polyglue_wire_call`.
final class NativeCall extends Struct {
  external NativeToken self;
  external NativeView arguments;
  external NativeView result;
  external NativeToken owner;
  external Pointer<Void> details;
}
