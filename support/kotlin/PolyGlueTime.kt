package polyglue.support.kotlin

import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// A date crosses as days since 1970-01-01 within the years 1 to 9999, so its range is checked in both directions.
private const val FirstEpochDay = -719162L
private const val LastEpochDay = 2932896L
private const val MicrosPerSecond = 1_000_000L
private const val NanosPerMicro = 1_000L

internal fun decodeDate(word: Long): LocalDate {
    if (word < FirstEpochDay || word > LastEpochDay) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
    }

    return LocalDate.ofEpochDay(word)
}

internal fun encodeDate(value: LocalDate): Long {
    val days = value.toEpochDay()

    if (days < FirstEpochDay || days > LastEpochDay) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
    }

    return days
}

// An instant crosses as UTC microseconds, split with floor division so a negative instant keeps non-negative nanoseconds.
internal fun decodeTimestamp(word: Long): Instant {
    val seconds = Math.floorDiv(word, MicrosPerSecond)
    val micros = Math.floorMod(word, MicrosPerSecond)
    return Instant.ofEpochSecond(seconds, micros * NanosPerMicro)
}

// An instant outside the microsecond range is rejected before its precision, because no rounding could make it fit.
internal fun encodeTimestamp(value: Instant): Long {
    val micros = try {
        Math.addExact(Math.multiplyExact(value.epochSecond, MicrosPerSecond), value.nano / NanosPerMicro)
    } catch (_: ArithmeticException) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
    }

    if (value.nano % NanosPerMicro != 0L) {
        throw PolyGlueRuntimeError(PolyGlueStatus.PrecisionLoss)
    }

    return micros
}

internal fun decodeDuration(word: Long): Duration = Duration.ofNanos(word)

internal fun encodeDuration(value: Duration): Long {
    try {
        return value.toNanos()
    } catch (_: ArithmeticException) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
    }
}
