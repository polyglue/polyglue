package polyglue.example

import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.util.TimeZone
import java.util.UUID
import polyglue.example.schedule.Meeting
import polyglue.example.schedule.Planner
import polyglue.example.schedule.Slot
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal object ScheduleChecks {
    // Kotlin passes variants with every payload kind and dates, instants and durations both ways, under a host time zone that is not UTC.
    fun verify() {
        val zone = TimeZone.getDefault()
        TimeZone.setDefault(TimeZone.getTimeZone("America/Sao_Paulo"))

        try {
            val planner = Planner.create()
            verifyVariants(planner)
            verifyTime(planner)
        } finally {
            TimeZone.setDefault(zone)
        }
    }

    private fun verifyVariants(planner: Planner) {
        val day = LocalDate.of(2024, 2, 29)
        val meeting = Meeting("review", day, Instant.parse("2024-02-29T09:00:00Z"), Duration.ofMinutes(30))

        check(planner.echo(Slot.Free) == Slot.Free)
        check(planner.echo(Slot.Busy("lunch")) == Slot.Busy("lunch"))
        check(planner.echo(Slot.Booked(meeting)) == Slot.Booked(meeting))
        check(planner.maybe(null) == null && planner.maybe(Slot.Busy("gym")) == Slot.Busy("gym"))
        check(planner.describe(Slot.Free) == "free" && planner.describe(Slot.Busy("lunch")) == "busy:lunch")
        check(planner.describe(Slot.Booked(meeting)) == "booked:review:${day.toEpochDay()}:1709197200000000:1800000000000")

        val reminder = KotlinReminder()
        val at = Instant.ofEpochSecond(1_700_000_000)
        check(planner.ring(Slot.Bell(reminder), at) == 1_700_000_000 && reminder.heard == at)
        check(planner.ring(Slot.Free, at) == -1)

        check(planner.ask(KotlinSlotSource(Slot.Busy("away"))) == "busy:away")
        check(planner.ask(KotlinSlotSource(Slot.Free)) == "free")
    }

    private fun verifyTime(planner: Planner) {
        check(planner.nextDay(LocalDate.of(2023, 12, 31)) == LocalDate.of(2024, 1, 1))
        check(planner.nextDay(LocalDate.of(1969, 12, 31)) == LocalDate.of(1970, 1, 1))
        check(planner.nextDay(LocalDate.of(1, 1, 1)) == LocalDate.of(1, 1, 2))

        check(planner.snooze(LocalTime.of(7, 30)) == LocalTime.of(7, 40))
        check(planner.snooze(LocalTime.parse("23:59:59.999999")) == LocalTime.parse("00:09:59.999999"))

        // A clock can count nanoseconds, and only whole microseconds cross.
        check(planner.snooze(LocalTime.MAX) == LocalTime.parse("00:09:59.999999"))
        check(planner.later(Instant.parse("2024-02-29T12:00:00.123456789Z"), Duration.ZERO) == Instant.parse("2024-02-29T12:00:00.123456Z"))
        check(planner.later(Instant.EPOCH.minusNanos(1), Duration.ZERO) == Instant.EPOCH.minusNanos(1_000))

        // The first and the last instant of the range cross, and one microsecond outside it does not.
        val first = Instant.ofEpochSecond(-9_223_372_036_855, 224_192_000)
        val last = Instant.ofEpochSecond(9_223_372_036_854, 775_807_000)
        check(planner.later(first, Duration.ZERO) == first && planner.later(last, Duration.ZERO) == last)
        check(status { planner.later(first.minusNanos(1), Duration.ZERO) } == PolyGlueStatus.InvalidArgument)
        check(status { planner.later(last.plusNanos(1_000), Duration.ZERO) } == PolyGlueStatus.InvalidArgument)

        val beforeEpoch = Instant.EPOCH.minusNanos(1_000)
        check(planner.later(beforeEpoch, Duration.ZERO) == beforeEpoch && beforeEpoch.toString() == "1969-12-31T23:59:59.999999Z")
        check(planner.later(Instant.EPOCH, Duration.ofMillis(1500)) == Instant.ofEpochMilli(1500))
        check(planner.span(Instant.EPOCH, Instant.ofEpochSecond(-2)) == Duration.ofSeconds(-2))

        // A uuid keeps its 16 network-order bytes, which are the most and least significant bits of java.util.UUID.
        val low = UUID.fromString("00000000-0000-4000-8000-0000000000ff")
        val high = UUID.fromString("ff000000-0000-4000-8000-000000000001")
        check(planner.newest(setOf(low, high), low) == high && high.mostSignificantBits ushr 56 == 0xffL)
        check(planner.meeting("standup", LocalDate.of(2024, 3, 10)) == Meeting("standup", LocalDate.of(2024, 3, 10), Instant.parse("2024-03-10T09:00:00Z"), Duration.ofMinutes(30)))

        check(status { planner.nextDay(LocalDate.of(10000, 1, 1)) } == PolyGlueStatus.InvalidArgument)
        check(status { planner.span(Instant.MAX, Instant.EPOCH) } == PolyGlueStatus.InvalidArgument)
        check(status { planner.later(Instant.EPOCH, Duration.ofSeconds(Long.MAX_VALUE)) } == PolyGlueStatus.InvalidArgument)
    }

    private fun status(call: () -> Unit): PolyGlueStatus? = (runCatching(call).exceptionOrNull() as? PolyGlueRuntimeError)?.status
}
