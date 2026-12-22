package conformance.pairs;

import java.util.List;
import java.util.function.UnaryOperator;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

/** Calls every operation of a partner from Java and records each passed case. */
final class JavaConsumer {
    private final Partner partner;
    private final String provider;

    JavaConsumer(Partner partner, String provider) {
        this.partner = partner;
        this.provider = provider;
    }

    void verify() {
        run(JavaCases.BOOLEANS, partner::nextBool, partner::echoBool);
        run(JavaCases.INT8, partner::nextInt8, partner::echoInt8);
        run(JavaCases.INT16, partner::nextInt16, partner::echoInt16);
        run(JavaCases.INT32, partner::nextInt32, partner::echoInt32);
        run(JavaCases.INT64, partner::nextInt64, partner::echoInt64);
        run(JavaCases.UINT8, partner::nextUint8, partner::echoUint8);
        run(JavaCases.UINT16, partner::nextUint16, partner::echoUint16);
        run(JavaCases.UINT32, partner::nextUint32, partner::echoUint32);
        run(JavaCases.UINT64, partner::nextUint64, partner::echoUint64);
        run(JavaCases.FLOAT32, partner::nextFloat32, partner::echoFloat32);
        run(JavaCases.FLOAT64, partner::nextFloat64, partner::echoFloat64);
        run(JavaCases.TEXTS, partner::nextText, partner::echoText);
        run(JavaCases.BYTES, partner::nextBytes, partner::echoBytes);
        verifyMalformedText();
    }

    private <T> void run(List<JavaCases.Case<T>> table, UnaryOperator<T> next, UnaryOperator<T> echo) {
        for (JavaCases.Case<T> item : table) {
            require(JavaCases.same(next.apply(item.value()), JavaCases.follow(table, item.value())), item.id(), "input-output");
            require(JavaCases.same(echo.apply(item.value()), item.value()), item.id(), "round-trip");
        }
    }

    // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
    private void verifyMalformedText() {
        PolyGlueStatus sent = failure(() -> partner.echoText(JavaCases.MALFORMED_TEXT));
        PolyGlueStatus received = failure(partner::malformedText);
        require(sent == PolyGlueStatus.InvalidArgument && received != PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values");
    }

    private static PolyGlueStatus failure(Runnable operation) {
        try {
            operation.run();
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }

        return PolyGlueStatus.Ok;
    }

    private void require(boolean condition, String id, String usage) {
        if (!condition) {
            throw new IllegalStateException(id + " " + usage + " java->" + provider + " returned another value");
        }

        Roster.passed(id, usage, "java", provider);
    }
}
