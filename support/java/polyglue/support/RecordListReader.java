package polyglue.support;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Unpacks a list that the native side packed in the layout RecordListWriter writes. A truncated or malformed list fails with InvalidDescriptor. */
public final class RecordListReader {
    private final ByteBuffer buffer;
    private final int width;
    private final int[] slots;
    private final int count;

    public RecordListReader(byte[] value, int width, int[] slots) {
        this.buffer = ByteBuffer.wrap(Values.decodeBytes(value)).order(ByteOrder.LITTLE_ENDIAN);
        this.width = width;
        this.slots = slots;
        long total = word();

        if (total < 0 || total > buffer.remaining() / (width * 8L)) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        this.count = (int) total;
    }

    public int count() {
        return count;
    }

    public long[] words() {
        long[] result = new long[width];

        for (int index = 0; index < width; ++index) {
            result[index] = word();
        }

        return result;
    }

    public byte[][] bytes() {
        if (slots.length == 0) {
            return null;
        }

        byte[][] result = new byte[width][];

        for (int slot : slots) {
            long size = word();

            if (size == -1L) {
                continue;
            }

            if (size < 0 || size > buffer.remaining()) {
                throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
            }

            byte[] bytes = new byte[(int) size];
            buffer.get(bytes);
            result[slot] = bytes;
        }

        return result;
    }

    public void finish() {
        if (buffer.hasRemaining()) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }
    }

    private long word() {
        if (buffer.remaining() < 8) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        return buffer.getLong();
    }
}
