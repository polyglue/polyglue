import 'dart:typed_data';

import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_cases.dart';

/// The partner that Dart implements.
final class DartPartner implements Partner {
  @override
  bool nextBool(bool value) => DartCases.follow(DartCases.booleans, value);

  @override
  int nextInt8(int value) => DartCases.follow(DartCases.int8, value);

  @override
  int nextInt16(int value) => DartCases.follow(DartCases.int16, value);

  @override
  int nextInt32(int value) => DartCases.follow(DartCases.int32, value);

  @override
  BigInt nextInt64(BigInt value) => DartCases.follow(DartCases.int64, value);

  @override
  int nextUint8(int value) => DartCases.follow(DartCases.uint8, value);

  @override
  int nextUint16(int value) => DartCases.follow(DartCases.uint16, value);

  @override
  int nextUint32(int value) => DartCases.follow(DartCases.uint32, value);

  @override
  BigInt nextUint64(BigInt value) => DartCases.follow(DartCases.uint64, value);

  @override
  double nextFloat32(double value) => DartCases.follow(DartCases.float32, value);

  @override
  double nextFloat64(double value) => DartCases.follow(DartCases.float64, value);

  @override
  String nextText(String value) => DartCases.follow(DartCases.texts, value);

  @override
  Uint8List nextBytes(Uint8List value) => DartCases.follow(DartCases.bytes, value);

  @override
  bool echoBool(bool value) => value;

  @override
  int echoInt8(int value) => value;

  @override
  int echoInt16(int value) => value;

  @override
  int echoInt32(int value) => value;

  @override
  BigInt echoInt64(BigInt value) => value;

  @override
  int echoUint8(int value) => value;

  @override
  int echoUint16(int value) => value;

  @override
  int echoUint32(int value) => value;

  @override
  BigInt echoUint64(BigInt value) => value;

  @override
  double echoFloat32(double value) => value;

  @override
  double echoFloat64(double value) => value;

  @override
  String echoText(String value) => value;

  @override
  Uint8List echoBytes(Uint8List value) => value;

  @override
  String malformedText() => DartCases.malformedText;
}
