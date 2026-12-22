package conformance.pairs;

import java.math.BigInteger;

/** The partner that Java implements. */
final class JavaPartner implements Partner {
    @Override
    public boolean nextBool(boolean value) {
        return JavaCases.follow(JavaCases.BOOLEANS, value);
    }

    @Override
    public byte nextInt8(byte value) {
        return JavaCases.follow(JavaCases.INT8, value);
    }

    @Override
    public short nextInt16(short value) {
        return JavaCases.follow(JavaCases.INT16, value);
    }

    @Override
    public int nextInt32(int value) {
        return JavaCases.follow(JavaCases.INT32, value);
    }

    @Override
    public long nextInt64(long value) {
        return JavaCases.follow(JavaCases.INT64, value);
    }

    @Override
    public short nextUint8(short value) {
        return JavaCases.follow(JavaCases.UINT8, value);
    }

    @Override
    public int nextUint16(int value) {
        return JavaCases.follow(JavaCases.UINT16, value);
    }

    @Override
    public long nextUint32(long value) {
        return JavaCases.follow(JavaCases.UINT32, value);
    }

    @Override
    public BigInteger nextUint64(BigInteger value) {
        return JavaCases.follow(JavaCases.UINT64, value);
    }

    @Override
    public float nextFloat32(float value) {
        return JavaCases.follow(JavaCases.FLOAT32, value);
    }

    @Override
    public double nextFloat64(double value) {
        return JavaCases.follow(JavaCases.FLOAT64, value);
    }

    @Override
    public String nextText(String value) {
        return JavaCases.follow(JavaCases.TEXTS, value);
    }

    @Override
    public byte[] nextBytes(byte[] value) {
        return JavaCases.follow(JavaCases.BYTES, value);
    }

    @Override
    public boolean echoBool(boolean value) {
        return value;
    }

    @Override
    public byte echoInt8(byte value) {
        return value;
    }

    @Override
    public short echoInt16(short value) {
        return value;
    }

    @Override
    public int echoInt32(int value) {
        return value;
    }

    @Override
    public long echoInt64(long value) {
        return value;
    }

    @Override
    public short echoUint8(short value) {
        return value;
    }

    @Override
    public int echoUint16(int value) {
        return value;
    }

    @Override
    public long echoUint32(long value) {
        return value;
    }

    @Override
    public BigInteger echoUint64(BigInteger value) {
        return value;
    }

    @Override
    public float echoFloat32(float value) {
        return value;
    }

    @Override
    public double echoFloat64(double value) {
        return value;
    }

    @Override
    public String echoText(String value) {
        return value;
    }

    @Override
    public byte[] echoBytes(byte[] value) {
        return value;
    }

    @Override
    public String malformedText() {
        return JavaCases.MALFORMED_TEXT;
    }
}
