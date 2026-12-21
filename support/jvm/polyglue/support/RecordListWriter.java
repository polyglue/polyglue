package polyglue.support;

import java.io.ByteArrayOutputStream;

/** Packs a list of records or other owned elements into one byte array for the native side. It holds the element count, then each element's words and the bytes of each of its byte slots, every number as a little-endian 64-bit word and an absent slot as -1. */
public final class RecordListWriter {
    private static final int MAX_VALUE_BYTES = 64 * 1024 * 1024;

    private final ByteArrayOutputStream output = new ByteArrayOutputStream();
    private final int[] slots;

    public RecordListWriter(int count, int[] slots) {
        this.slots = slots;
        word(count);
    }

    public void element(long[] words, byte[][] bytes, int failure) {
        for (long value : words) {
            word(value);
        }

        for (int slot : slots) {
            byte[] value = bytes == null ? null : bytes[slot];

            if (value == null) {
                word(-1L);
                continue;
            }

            word(value.length);
            output.write(value, 0, value.length);
        }

        if (output.size() > MAX_VALUE_BYTES) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.of(failure));
        }
    }

    public byte[] toByteArray() {
        return output.toByteArray();
    }

    private void word(long value) {
        for (int index = 0; index < 8; ++index) {
            output.write((int) (value >>> (index * 8)) & 0xff);
        }
    }
}
