import 'dart:ffi';

import 'package:polyglue_generated_arithmetic/polyglue_generated_arithmetic.dart';

// Each library reports an ABI version or token size the bridge does not support, so attaching fails before any call reaches it.
void main(List<String> arguments) {
  for (final path in arguments) {
    try {
      NativeBindings.attach(DynamicLibrary.open(path));
    } on PolyGlueError catch (error) {
      if (error.status != PolyGlueStatus.incompatibleAbi) {
        throw StateError('Expected incompatibleAbi from $path, received ${error.status}');
      }

      continue;
    }

    throw StateError('Attached a library built for another ABI: $path');
  }

  print('Dart ABI mismatch rejection passed');
}
