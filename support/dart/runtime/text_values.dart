import 'dart:convert';
import 'dart:typed_data';

import 'polyglue_error.dart';

int textByteLength(String value, PolyGlueStatus invalid, int limit) {
  var size = 0;
  for (final scalar in _textScalars(value, invalid)) {
    size += scalar < 0x80
        ? 1
        : scalar < 0x800
        ? 2
        : scalar < 0x10000
        ? 3
        : 4;
    if (size > limit) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }
  }
  return size;
}

void writeUtf8(String value, Uint8List data, PolyGlueStatus invalid) {
  var offset = 0;

  for (final scalar in _textScalars(value, invalid)) {
    if (scalar < 0x80) {
      data[offset++] = scalar;
    } else if (scalar < 0x800) {
      data[offset++] = 0xc0 | (scalar >> 6);
      data[offset++] = 0x80 | (scalar & 0x3f);
    } else {
      if (scalar > 0xffff) {
        data[offset++] = 0xf0 | (scalar >> 18);
        data[offset++] = 0x80 | ((scalar >> 12) & 0x3f);
      } else {
        data[offset++] = 0xe0 | (scalar >> 12);
      }

      data[offset++] = 0x80 | ((scalar >> 6) & 0x3f);
      data[offset++] = 0x80 | (scalar & 0x3f);
    }
  }
}

String readUtf8(Uint8List data) {
  var start = 0;

  while (start + 3 <= data.length && data[start] == 0xef && data[start + 1] == 0xbb && data[start + 2] == 0xbf) {
    start += 3;
  }

  try {
    final text = const Utf8Decoder().convert(data, start);
    return start == 0 ? text : '\uFEFF' * (start ~/ 3) + text;
  } on FormatException {
    throw const PolyGlueError(PolyGlueStatus.invalidDescriptor);
  }
}

Iterable<int> _textScalars(String text, PolyGlueStatus invalid) sync* {
  for (var i = 0; i < text.length; ++i) {
    final first = text.codeUnitAt(i);

    if (first < 0xd800 || first > 0xdfff) {
      yield first;
      continue;
    }

    if (first > 0xdbff || ++i == text.length) {
      throw PolyGlueError(invalid);
    }

    final second = text.codeUnitAt(i);
    if (second < 0xdc00 || second > 0xdfff) {
      throw PolyGlueError(invalid);
    }

    yield 0x10000 + ((first - 0xd800) << 10) + second - 0xdc00;
  }
}
