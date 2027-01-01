import 'dart:typed_data';

import 'array_codec.dart';
import 'big_integer_codec.dart';
import 'boolean_codec.dart';
import 'data_codec.dart';
import 'date_codec.dart';
import 'duration_codec.dart';
import 'float32_codec.dart';
import 'float64_codec.dart';
import 'integer_codec.dart';
import 'text_codec.dart';
import 'time_codec.dart';
import 'timestamp_codec.dart';
import 'uuid_codec.dart';
import 'view_codec.dart';
import 'void_codec.dart';
import 'word_codec.dart';

/// The codecs of the types the IDL has built in.
abstract final class Codecs {
  static const nothing = VoidCodec();
  static const boolean = BooleanCodec();
  static const int8 = IntegerCodec(-0x80, 0x7f, IntegerCodec.readInt8, IntegerCodec.write8);
  static const uint8 = IntegerCodec(0, 0xff, IntegerCodec.readUint8, IntegerCodec.write8);
  static const int16 = IntegerCodec(-0x8000, 0x7fff, IntegerCodec.readInt16, IntegerCodec.write16);
  static const uint16 = IntegerCodec(0, 0xffff, IntegerCodec.readUint16, IntegerCodec.write16);
  static const int32 = IntegerCodec(-0x80000000, 0x7fffffff, IntegerCodec.readInt32, IntegerCodec.write32);
  static const uint32 = IntegerCodec(0, 0xffffffff, IntegerCodec.readUint32, IntegerCodec.write32);
  static const int64 = BigIntegerCodec(signed: true);
  static const uint64 = BigIntegerCodec(signed: false);
  static const word = WordCodec();
  static const float32 = Float32Codec();
  static const float64 = Float64Codec();
  static const text = TextCodec();
  static const bytes = ArrayCodec<Uint8List>(1, ArrayCodec.uint8);
  static const date = DateCodec();
  static const time = TimeCodec();
  static const timestamp = TimestampCodec();
  static const duration = DurationCodec();
  static const uuid = UuidCodec();
  static const data = DataCodec();
  static const view = ViewCodec(writable: false);
  static const mutableView = ViewCodec(writable: true);
  static const int8Array = ArrayCodec<Int8List>(1, ArrayCodec.int8);
  static const uint8Array = ArrayCodec<Uint8List>(1, ArrayCodec.uint8);
  static const int16Array = ArrayCodec<Int16List>(2, ArrayCodec.int16);
  static const uint16Array = ArrayCodec<Uint16List>(2, ArrayCodec.uint16);
  static const int32Array = ArrayCodec<Int32List>(4, ArrayCodec.int32);
  static const uint32Array = ArrayCodec<Uint32List>(4, ArrayCodec.uint32);
  static const wordArray = ArrayCodec<Int64List>(8, ArrayCodec.int64);
  static const float32Array = ArrayCodec<Float32List>(4, ArrayCodec.float32);
  static const float64Array = ArrayCodec<Float64List>(8, ArrayCodec.float64);
}
