package polyglue.support;

import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;

/** The conversions generated Java code uses between java.time values and the words that cross JNI. */
public final class TimeValues {
    private static final long FIRST_EPOCH_DAY = -719162L;
    private static final long LAST_EPOCH_DAY = 2932896L;
    private static final long MICROS_PER_SECOND = 1_000_000L;
    private static final long NANOS_PER_MICRO = 1_000L;

    private TimeValues() {}

    public static LocalDate decodeDate(long word) {
        if (word < FIRST_EPOCH_DAY || word > LAST_EPOCH_DAY) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        return LocalDate.ofEpochDay(word);
    }

    public static long encodeDate(LocalDate value) {
        long days = Values.require(value).toEpochDay();

        if (days < FIRST_EPOCH_DAY || days > LAST_EPOCH_DAY) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        return days;
    }

    // An instant crosses as UTC microseconds, split with floor division so a negative instant keeps non-negative nanoseconds.
    public static Instant decodeTimestamp(long word) {
        return Instant.ofEpochSecond(Math.floorDiv(word, MICROS_PER_SECOND), Math.floorMod(word, MICROS_PER_SECOND) * NANOS_PER_MICRO);
    }

    // An instant outside the microsecond range is rejected before its precision, because no rounding could make it fit.
    public static long encodeTimestamp(Instant value) {
        Instant instant = Values.require(value);
        long micros;

        try {
            micros = Math.addExact(Math.multiplyExact(instant.getEpochSecond(), MICROS_PER_SECOND), instant.getNano() / NANOS_PER_MICRO);
        } catch (ArithmeticException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        if (instant.getNano() % NANOS_PER_MICRO != 0L) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.PrecisionLoss);
        }

        return micros;
    }

    public static Duration decodeDuration(long word) {
        return Duration.ofNanos(word);
    }

    public static long encodeDuration(Duration value) {
        try {
            return Values.require(value).toNanos();
        } catch (ArithmeticException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }
    }

    // The two words are bytes 0 to 7 and 8 to 15 in network order, which are exactly the most and least significant bits of a UUID.
}
