import 'dart:ffi';

import 'polyglue_bytes_view.dart';

/// The size of one native bytes view, which bounds how many items a list of text or bytes can hold.
final bytesViewSize = sizeOf<PolyGlueBytesView>();
