package polyglue.support;

import java.math.BigInteger;
import java.nio.ByteBuffer;
import java.nio.CharBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.util.UUID;

/** The conversions generated Java code uses between Java values and the words and byte slots that cross JNI. */
public final class Values {
    private static final int MAX_VALUE_BYTES = 64 * 1024 * 1024;
    private static final long FIRST_EPOCH_DAY = -719162L;
    private static final long LAST_EPOCH_DAY = 2932896L;
    private static final long MICROS_PER_SECOND = 1_000_000L;
    private static final long NANOS_PER_MICRO = 1_000L;
    private static final BigInteger UNSIGNED_LONG_LIMIT = BigInteger.ONE.shiftLeft(64);

    private Values() {}

    public static boolean decodeBoolean(long word) {
        if (word == 0L) {
            return false;
        }

        if (word == 1L) {
            return true;
        }

        throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
    }

    /** The byte slot at an index, or null when the call carries no byte slots. */
    public static byte[] slot(byte[][] references, int index) {
        return references == null ? null : references[index];
    }

    public static <T> T require(T value) {
        if (value == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        return value;
    }

    public static byte[] decodeBytes(byte[] value) {
        if (value == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        return value;
    }

    public static byte[] encodeBytes(byte[] value) {
        byte[] bytes = require(value);

        if (bytes.length > MAX_VALUE_BYTES) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        }

        return bytes;
    }

    // Text crosses as strict UTF-8, so an unpaired surrogate fails with the status the call gives invalid input.
    public static byte[] encodeText(String value, int invalid) {
        String text = require(value);

        if ((long) text.length() * 3L > MAX_VALUE_BYTES && utf8Length(text, invalid) > MAX_VALUE_BYTES) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        }

        try {
            ByteBuffer encoded = StandardCharsets.UTF_8.newEncoder().onMalformedInput(CodingErrorAction.REPORT).onUnmappableCharacter(CodingErrorAction.REPORT).encode(CharBuffer.wrap(text));
            byte[] bytes = new byte[encoded.remaining()];
            encoded.get(bytes);
            return bytes;
        } catch (CharacterCodingException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.of(invalid));
        }
    }

    public static String decodeText(byte[] value) {
        byte[] bytes = decodeBytes(value);

        try {
            return StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT).onUnmappableCharacter(CodingErrorAction.REPORT).decode(ByteBuffer.wrap(bytes)).toString();
        } catch (CharacterCodingException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }
    }

    private static long utf8Length(String text, int invalid) {
        long length = 0;

        for (int index = 0; index < text.length(); ++index) {
            char unit = text.charAt(index);

            if (unit < 0x80) {
                length += 1;
            } else if (unit < 0x800) {
                length += 2;
            } else if (Character.isHighSurrogate(unit) && index + 1 < text.length() && Character.isLowSurrogate(text.charAt(index + 1))) {
                length += 4;
                ++index;
            } else if (Character.isSurrogate(unit)) {
                throw new PolyGlueRuntimeError(PolyGlueStatus.of(invalid));
            } else {
                length += 3;
            }
        }

        return length;
    }

    // Java has no unsigned types, so an unsigned value widens to the next signed type and is checked against its range when it crosses.
    public static long encodeUnsigned(long value, long maximum) {
        if (value < 0 || value > maximum) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        return value;
    }

    public static long encodeUnsigned64(BigInteger value) {
        BigInteger checked = require(value);

        if (checked.signum() < 0 || checked.compareTo(UNSIGNED_LONG_LIMIT) >= 0) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        return checked.longValue();
    }

    public static BigInteger decodeUnsigned64(long word) {
        BigInteger value = BigInteger.valueOf(word);
        return word < 0 ? value.add(UNSIGNED_LONG_LIMIT) : value;
    }

    // A date crosses as days since 1970-01-01 within the years 1 to 9999, so its range is checked in both directions.
    public static LocalDate decodeDate(long word) {
        if (word < FIRST_EPOCH_DAY || word > LAST_EPOCH_DAY) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor);
        }

        return LocalDate.ofEpochDay(word);
    }

    public static long encodeDate(LocalDate value) {
        long days = require(value).toEpochDay();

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
        Instant instant = require(value);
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
            return require(value).toNanos();
        } catch (ArithmeticException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }
    }

    // The two words are bytes 0 to 7 and 8 to 15 in network order, which are exactly the most and least significant bits of a UUID.
    public static void writeUuid(UUID value, long[] words, int offset) {
        UUID uuid = require(value);
        words[offset] = uuid.getMostSignificantBits();
        words[offset + 1] = uuid.getLeastSignificantBits();
    }

    public static void writeReference(long[] owner, long[] words, int offset) {
        System.arraycopy(owner, 0, words, offset, 4);
    }
}
