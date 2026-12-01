import 'dart:convert';
import 'dart:typed_data';

import 'package:polyglue_generated_messages/polyglue_generated_messages.dart';

final class CheckingStore implements Store {
  @override
  Packet echo(Packet input) => input;

  @override
  String text(String input) => switch (input) {
    'provider error' => throw const PolyGlueError(PolyGlueStatus.providerFailed),
    'invalid Dart result' => String.fromCharCode(0xd800),
    _ => input,
  };

  @override
  Uint8List binary(Uint8List input) => input;

  @override
  BigInt length(String input) => BigInt.from(utf8.encode(input).length);
}
