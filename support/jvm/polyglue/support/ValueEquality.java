package polyglue.support;

import java.util.Arrays;
import java.util.Collection;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Objects;

/** Compares values by content where they hold an array, which the JVM compares by identity. */
public final class ValueEquality {
    private ValueEquality() {}

    public static boolean same(Object first, Object second) {
        if (first instanceof List && second instanceof List) {
            return sameElements((List<?>) first, (List<?>) second);
        }

        if (first instanceof Map && second instanceof Map) {
            return sameEntries((Map<?, ?>) first, (Map<?, ?>) second);
        }

        return Objects.deepEquals(first, second);
    }

    /** The hash of some values in order, where equal values have equal hashes. */
    public static int hash(Object... values) {
        int result = 1;

        for (Object value : values) {
            result = 31 * result + hashOf(value);
        }

        return result;
    }

    private static boolean sameElements(Collection<?> first, Collection<?> second) {
        if (first.size() != second.size()) {
            return false;
        }

        Iterator<?> others = second.iterator();

        for (Object item : first) {
            if (!same(item, others.next())) {
                return false;
            }
        }

        return true;
    }

    private static boolean sameEntries(Map<?, ?> first, Map<?, ?> second) {
        if (first.size() != second.size()) {
            return false;
        }

        for (Map.Entry<?, ?> entry : first.entrySet()) {
            if (!second.containsKey(entry.getKey()) || !same(entry.getValue(), second.get(entry.getKey()))) {
                return false;
            }
        }

        return true;
    }

    private static int hashOf(Object value) {
        if (value instanceof List) {
            return hash(((List<?>) value).toArray());
        }

        if (value instanceof Map) {
            int result = 0;

            for (Map.Entry<?, ?> entry : ((Map<?, ?>) value).entrySet()) {
                result += Objects.hashCode(entry.getKey()) ^ hashOf(entry.getValue());
            }

            return result;
        }

        // The array around the value lets Arrays hash an array of any type by its content.
        return Arrays.deepHashCode(new Object[] {value});
    }
}
