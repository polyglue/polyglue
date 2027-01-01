package conformance.pairs.kotlin

import conformance.pairs.Access
import conformance.pairs.Badge
import conformance.pairs.Level
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.util.UUID

/** The dates, times, identifiers, enums and flags of Kotlin. */
internal object KotlinStampCases {
    val dates = listOf("time-uuid.date.calendar" to LocalDate.parse("2024-02-29"), "time-uuid.date.timezone-independence" to LocalDate.parse("9999-12-31"))
    val times = listOf("time-uuid.time.time-of-day" to LocalTime.of(9, 30), "time-uuid.time.end-of-day" to LocalTime.parse("23:59:59.999999"))
    val timestamps = listOf("time-uuid.timestamp.utc-instant" to Instant.ofEpochSecond(1_000_000_000), "time-uuid.timestamp.precision" to Instant.EPOCH.minusMillis(1))
    val durations = listOf("time-uuid.duration.precision" to Duration.ofHours(48).plusNanos(1_000), "time-uuid.duration.negative" to Duration.ofNanos(-1_500_001_000))
    val uuids = listOf("" to UUID.fromString("ffeeddcc-bbaa-4988-8766-554433221100"), "time-uuid.uuid.canonical-bytes" to UUID.fromString("00112233-4455-4677-8899-aabbccddeeff"))
    val levels = listOf("" to Level.LOW, "" to Level.MIDDLE, "named-types.enum.members" to Level.HIGH)
    val accesses = listOf("" to Access(0), "" to Access.BACK, "named-types.flags.combined" to Access.FRONT.or(Access.ROOF))
    val badges = listOf("" to Badge(Level.LOW, Access.FRONT.or(Access.ROOF)), "" to Badge(Level.HIGH, Access(0)))
    val distantDate: LocalDate = LocalDate.of(10_000, 1, 1)
    val unknownAccess = Access(4)

    // An enum of Kotlin holds its members alone, so nothing has the value that no member names.
    fun unknownLevel(): Level = Level.entries.first { it.rawValue == 99 }
}
