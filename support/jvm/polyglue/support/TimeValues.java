package polyglue.support;

import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.time.LocalTime;

/** Converts the types of java.time to the numbers that cross. What is smaller than a microsecond is dropped from a time and an instant. */
final class TimeValues {
    private static final long MICROS_PER_SECOND = 1_000_000L;
    private static final long NANOS_PER_MICRO = 1_000L;

    private TimeValues() {}

    /** The name JNI has for a type. An Android app that desugars the core library has its own copy of java.time under another name. */
    static String descriptor(String type) {
        return "L" + named(type).getName().replace('.', '/') + ";";
    }

    private static Class<?> named(String type) {
        switch (type) {
            case "LocalDate":
                return LocalDate.class;
            case "LocalTime":
                return LocalTime.class;
            case "Instant":
                return Instant.class;
            default:
                return Duration.class;
        }
    }

    static LocalDate toDate(int days) {
        return LocalDate.ofEpochDay(days);
    }

    static int fromDate(LocalDate value) {
        long days = value.toEpochDay();

        if (days != (int) days) {
            throw outside();
        }

        return (int) days;
    }

    static LocalTime toTime(long micros) {
        return LocalTime.ofNanoOfDay(micros * NANOS_PER_MICRO);
    }

    static long fromTime(LocalTime value) {
        return value.toNanoOfDay() / NANOS_PER_MICRO;
    }

    static Instant toInstant(long micros) {
        return Instant.ofEpochSecond(Math.floorDiv(micros, MICROS_PER_SECOND), Math.floorMod(micros, MICROS_PER_SECOND) * NANOS_PER_MICRO);
    }

    static long fromInstant(Instant value) {
        long seconds = value.getEpochSecond();
        long micros = value.getNano() / NANOS_PER_MICRO;

        try {
            // The start of the first second is outside the range, so a negative second counts back from its end.
            if (seconds < 0) {
                return Math.addExact(Math.multiplyExact(seconds + 1, MICROS_PER_SECOND), micros - MICROS_PER_SECOND);
            }

            return Math.addExact(Math.multiplyExact(seconds, MICROS_PER_SECOND), micros);
        } catch (ArithmeticException error) {
            throw outside();
        }
    }

    static Duration toDuration(long nanos) {
        return Duration.ofNanos(nanos);
    }

    static long fromDuration(Duration value) {
        try {
            return value.toNanos();
        } catch (ArithmeticException error) {
            throw outside();
        }
    }

    private static PolyGlueRuntimeError outside() {
        return new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument, new PolyGlueErrorDetails("", "call", "A date or a time is outside the range of its type"));
    }
}
