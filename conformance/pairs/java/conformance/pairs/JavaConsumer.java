package conformance.pairs;

import polyglue.support.PolyGlueStatus;

/** Calls every operation of a partner from Java and records each passed case. */
final class JavaConsumer {
    private final Partner partner;
    private final JavaRecorder recorder;

    JavaConsumer(Partner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        recorder.run(JavaCases.BOOLEANS, partner::nextBool, partner::echoBool);
        recorder.run(JavaCases.INT8, partner::nextInt8, partner::echoInt8);
        recorder.run(JavaCases.INT16, partner::nextInt16, partner::echoInt16);
        recorder.run(JavaCases.INT32, partner::nextInt32, partner::echoInt32);
        recorder.run(JavaCases.INT64, partner::nextInt64, partner::echoInt64);
        recorder.run(JavaCases.UINT8, partner::nextUint8, partner::echoUint8);
        recorder.run(JavaCases.UINT16, partner::nextUint16, partner::echoUint16);
        recorder.run(JavaCases.UINT32, partner::nextUint32, partner::echoUint32);
        recorder.run(JavaCases.UINT64, partner::nextUint64, partner::echoUint64);
        recorder.run(JavaCases.FLOAT32, partner::nextFloat32, partner::echoFloat32);
        recorder.run(JavaCases.FLOAT64, partner::nextFloat64, partner::echoFloat64);
        recorder.run(JavaCases.TEXTS, partner::nextText, partner::echoText);
        recorder.run(JavaCases.BYTES, partner::nextBytes, partner::echoBytes);
        verifyMalformedText();
    }

    // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    private void verifyMalformedText() {
        PolyGlueStatus sent = JavaRecorder.failure(() -> partner.echoText(JavaCases.MALFORMED_TEXT));
        PolyGlueStatus received = JavaRecorder.failure(partner::malformedText);
        recorder.require(sent == PolyGlueStatus.InvalidArgument && received != PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values");
    }
}
