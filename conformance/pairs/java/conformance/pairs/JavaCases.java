package conformance.pairs;

import java.math.BigInteger;
import java.util.Arrays;
import java.util.List;

/** The case values of Java, written apart from those of every other host. */
final class JavaCases {
    /** One named value of a case table. */
    record Case<T>(String id, T value) {}

    static final List<Case<Boolean>> BOOLEANS = List.of(new Case<>("scalars.bool.false", false), new Case<>("scalars.bool.true", true));
    static final List<Case<Byte>> INT8 = integers("int8", Byte.MIN_VALUE, Byte.MAX_VALUE, (byte) 0);
    static final List<Case<Short>> INT16 = integers("int16", Short.MIN_VALUE, Short.MAX_VALUE, (short) 0);
    static final List<Case<Integer>> INT32 = integers("int32", Integer.MIN_VALUE, Integer.MAX_VALUE, 0);
    static final List<Case<Long>> INT64 = integers("int64", Long.MIN_VALUE, Long.MAX_VALUE, 0L);
    static final List<Case<Short>> UINT8 = integers("uint8", (short) 0, (short) 255, (short) 0);
    static final List<Case<Integer>> UINT16 = integers("uint16", 0, 65_535, 0);
    static final List<Case<Long>> UINT32 = integers("uint32", 0L, 4_294_967_295L, 0L);
    static final List<Case<BigInteger>> UINT64 = integers("uint64", BigInteger.ZERO, new BigInteger("18446744073709551615"), BigInteger.ZERO);
    static final List<Case<Float>> FLOAT32 = floats("float32", -0.0f, Float.NaN, Float.POSITIVE_INFINITY, Float.MIN_VALUE, Float.MAX_VALUE);
    static final List<Case<Double>> FLOAT64 = floats("float64", -0.0, Double.NaN, Double.POSITIVE_INFINITY, Double.MIN_VALUE, Double.MAX_VALUE);
    // The accent of the word is a separate code point, so a host that normalizes text fails.
    static final List<Case<String>> TEXTS = List.of(new Case<>("strings.string.empty", ""), new Case<>("strings.string.unicode", "Ac\u0327a\u0303o \u6771\u4EAC \uD83C\uDF89"), new Case<>("strings.string.embedded-nul", "a\0b"));
    static final List<Case<byte[]>> BYTES = List.of(new Case<>("strings.bytes.empty", new byte[0]), new Case<>("strings.bytes.embedded-nul", new byte[] {0, 1, 0, -1}), new Case<>("strings.bytes.large", large()));
    // A surrogate without its pair has no UTF-8 form.
    static final String MALFORMED_TEXT = "a\uD800b";

    private JavaCases() {}

    /** The value after a known one. The first match counts, because the minimum of an unsigned type is zero. */
    static <T> T follow(List<Case<T>> table, T value) {
        for (int index = 0; index < table.size(); index++) {
            if (same(table.get(index).value(), value)) {
                return table.get((index + 1) % table.size()).value();
            }
        }

        throw new IllegalArgumentException("Java received a value that is not a case");
    }

    /** Boxed floats are equal when their bits are equal, and every NaN is equal. */
    static boolean same(Object left, Object right) {
        return left instanceof byte[] first && right instanceof byte[] second ? Arrays.equals(first, second) : left.equals(right);
    }

    private static <T> List<Case<T>> integers(String type, T minimum, T maximum, T zero) {
        return List.of(new Case<>("scalars." + type + ".minimum", minimum), new Case<>("scalars." + type + ".maximum", maximum), new Case<>("scalars." + type + ".zero", zero));
    }

    private static <T> List<Case<T>> floats(String type, T negativeZero, T nan, T infinity, T subnormal, T maximum) {
        return List.of(new Case<>("scalars." + type + ".negative-zero", negativeZero), new Case<>("scalars." + type + ".nan", nan), new Case<>("scalars." + type + ".infinity", infinity), new Case<>("scalars." + type + ".subnormal", subnormal), new Case<>("scalars." + type + ".maximum", maximum));
    }

    private static byte[] large() {
        byte[] bytes = new byte[1 << 20];

        for (int index = 0; index < bytes.length; index++) {
            bytes[index] = (byte) (index * 31L % 251);
        }

        return bytes;
    }
}
