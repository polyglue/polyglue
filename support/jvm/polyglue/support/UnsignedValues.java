package polyglue.support;

import java.math.BigInteger;

/** Holds an unsigned 64-bit number in a BigInteger, because Java has no type for it. */
final class UnsignedValues {
    private static final BigInteger RANGE = BigInteger.ONE.shiftLeft(64);

    private UnsignedValues() {}

    static BigInteger toUnsigned(long value) {
        BigInteger signed = BigInteger.valueOf(value);
        return value < 0 ? signed.add(RANGE) : signed;
    }

    static long fromUnsigned(BigInteger value) {
        if (value.signum() < 0 || value.bitLength() > 64) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument, new PolyGlueErrorDetails("", "call", "A number is outside the range of its type"));
        }

        return value.longValue();
    }
}
