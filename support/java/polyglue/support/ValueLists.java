package polyglue.support;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Iterator;
import java.util.List;
import java.util.Objects;

/** The packed lists and scalar arrays generated Java code exchanges through byte slots. */
public final class ValueLists {
    private static final int MAX_VALUE_BYTES = 64 * 1024 * 1024;
    private static final int WORD_BYTES = 8;
    private static final int MAX_LIST_ELEMENTS = MAX_VALUE_BYTES / 16;

    private ValueLists() {}

    /** A buffer in native byte order for the given number of elements of one width. */
    public static ByteBuffer allocateScalarArray(int count, int width) {
        if (count > MAX_VALUE_BYTES / width) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        }

        return ByteBuffer.allocate(count * width).order(ByteOrder.nativeOrder());
    }

    /** The elements of a scalar array in native byte order, checked to be whole elements. */
    public static ByteBuffer decodeScalarArray(byte[] bytes, int width) {
        byte[] value = Values.decodeBytes(bytes);

        if (value.length % width != 0) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        if (value.length > MAX_VALUE_BYTES) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        }

        return ByteBuffer.wrap(value).order(ByteOrder.nativeOrder());
    }

    public static byte[] encodeTextList(List<String> values, int invalid) {
        List<String> items = Values.require(values);
        List<byte[]> encoded = new ArrayList<>(items.size());

        for (String item : items) {
            encoded.add(Values.encodeText(item, invalid));
        }

        return pack(encoded, invalid);
    }

    public static byte[] encodeByteList(List<byte[]> values, int invalid) {
        List<byte[]> items = Values.require(values);

        for (byte[] item : items) {
            if (item == null) {
                throw new PolyGlueRuntimeError(PolyGlueStatus.of(invalid));
            }
        }

        return pack(items, invalid);
    }

    public static List<String> decodeTextList(byte[] value) {
        List<byte[]> items = unpack(value);
        List<String> texts = new ArrayList<>(items.size());

        for (byte[] item : items) {
            texts.add(Values.decodeText(item));
        }

        return Collections.unmodifiableList(texts);
    }

    public static List<byte[]> decodeByteList(byte[] value) {
        return Collections.unmodifiableList(unpack(value));
    }

    /** An unmodifiable copy of a list, with its own copy of every byte array, that rejects a null element. */
    public static <T> List<T> copy(List<T> values) {
        List<T> items = new ArrayList<>(Objects.requireNonNull(values, "values").size());

        for (T item : values) {
            Objects.requireNonNull(item, "element");
            @SuppressWarnings("unchecked")
            T copied = item instanceof byte[] ? (T) ((byte[]) item).clone() : item;
            items.add(copied);
        }

        return Collections.unmodifiableList(items);
    }

    /** Whether two lists hold equal elements, comparing byte arrays by content. */
    public static boolean same(List<?> first, List<?> second) {
        if (first == null || second == null) {
            return first == second;
        }

        if (first.size() != second.size()) {
            return false;
        }

        Iterator<?> right = second.iterator();

        for (Object item : first) {
            Object other = right.next();
            boolean equal = item instanceof byte[] && other instanceof byte[] ? Arrays.equals((byte[]) item, (byte[]) other) : Objects.equals(item, other);

            if (!equal) {
                return false;
            }
        }

        return true;
    }

    public static int hash(List<?> values) {
        if (values == null) {
            return 0;
        }

        int result = 1;

        for (Object item : values) {
            result = 31 * result + (item instanceof byte[] ? Arrays.hashCode((byte[]) item) : Objects.hashCode(item));
        }

        return result;
    }

    // A packed list is a little-endian count, the end offset of every element and then the element bytes.
    private static byte[] pack(List<byte[]> items, int invalid) {
        int count = items.size();

        if (count > MAX_LIST_ELEMENTS) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        }

        long size = (long) (count + 1) * WORD_BYTES;

        for (byte[] item : items) {
            size += item.length;

            if (size > MAX_VALUE_BYTES) {
                throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
            }
        }

        byte[] packed = new byte[(int) size];
        ByteBuffer table = ByteBuffer.wrap(packed).order(ByteOrder.LITTLE_ENDIAN);
        int payloadStart = (count + 1) * WORD_BYTES;
        int start = payloadStart;
        table.putLong(count);

        for (byte[] item : items) {
            System.arraycopy(item, 0, packed, start, item.length);
            start += item.length;
            table.putLong(start - payloadStart);
        }

        return packed;
    }

    private static List<byte[]> unpack(byte[] value) {
        byte[] packed = Values.decodeBytes(value);

        if (packed.length < WORD_BYTES || packed.length > MAX_VALUE_BYTES) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        ByteBuffer table = ByteBuffer.wrap(packed).order(ByteOrder.LITTLE_ENDIAN);
        long count = table.getLong();

        if (count < 0 || count > MAX_LIST_ELEMENTS) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        int payloadStart = ((int) count + 1) * WORD_BYTES;

        if (payloadStart > packed.length) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        int size = packed.length - payloadStart;
        int start = 0;
        List<byte[]> items = new ArrayList<>((int) count);

        for (long index = 0; index < count; ++index) {
            long end = table.getLong();

            if (end < start || end > size) {
                throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
            }

            items.add(Arrays.copyOfRange(packed, payloadStart + start, payloadStart + (int) end));
            start = (int) end;
        }

        if (start != size) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        return items;
    }
}
