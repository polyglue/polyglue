package conformance.pairs;

import java.util.Arrays;
import polyglue.support.PolyGlueData;

/** Bytes that count up from the first one, and their sum. */
final class JavaBytes {
    private JavaBytes() {}

    static byte[] range(int first, int size) {
        byte[] bytes = new byte[size];

        for (int index = 0; index < size; ++index) {
            bytes[index] = (byte) (first + index);
        }

        return bytes;
    }

    static PolyGlueData create(int first, int size) {
        PolyGlueData data = PolyGlueData.allocate(size);
        data.write(range(first, size));
        return data;
    }

    static boolean are(PolyGlueData data, int first, int size) {
        return Arrays.equals(data.toByteArray(), range(first, size));
    }

    static long sum(PolyGlueData data) {
        long total = 0;

        for (byte value : data.toByteArray()) {
            total += Byte.toUnsignedInt(value);
        }

        return total;
    }
}
