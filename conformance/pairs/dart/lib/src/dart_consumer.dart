import 'package:conformance_pairs/conformance_pairs.dart';

import 'dart_cases.dart';
import 'dart_recorder.dart';

/// Calls every operation of a partner from Dart and records each passed case.
final class DartConsumer {
  DartConsumer(this.partner, String provider) : recorder = DartRecorder(provider);

  final Partner partner;
  final DartRecorder recorder;

  void verify() {
    recorder.run(DartCases.booleans, partner.nextBool, partner.echoBool);
    recorder.run(DartCases.int8, partner.nextInt8, partner.echoInt8);
    recorder.run(DartCases.int16, partner.nextInt16, partner.echoInt16);
    recorder.run(DartCases.int32, partner.nextInt32, partner.echoInt32);
    recorder.run(DartCases.int64, partner.nextInt64, partner.echoInt64);
    recorder.run(DartCases.uint8, partner.nextUint8, partner.echoUint8);
    recorder.run(DartCases.uint16, partner.nextUint16, partner.echoUint16);
    recorder.run(DartCases.uint32, partner.nextUint32, partner.echoUint32);
    recorder.run(DartCases.uint64, partner.nextUint64, partner.echoUint64);
    recorder.run(DartCases.float32, partner.nextFloat32, partner.echoFloat32);
    recorder.run(DartCases.float64, partner.nextFloat64, partner.echoFloat64);
    recorder.run(DartCases.texts, partner.nextText, partner.echoText);
    recorder.run(DartCases.bytes, partner.nextBytes, partner.echoBytes);
    _verifyMalformedText();
  }

  // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
  void _verifyMalformedText() {
    final sent = DartRecorder.failure(() => partner.echoText(DartCases.malformedText));
    final received = DartRecorder.failure(partner.malformedText);
    recorder.require(sent == PolyGlueStatus.invalidArgument && received != null, 'strings.string.invalid-encoding', 'invalid-values');
  }
}
