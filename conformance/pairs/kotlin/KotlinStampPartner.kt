package conformance.pairs.kotlin

import conformance.pairs.Access
import conformance.pairs.Badge
import conformance.pairs.Level
import java.time.Duration
import java.time.Instant
import java.time.LocalDate
import java.time.LocalTime
import java.util.UUID

/** The partner that Kotlin implements for dates, times, identifiers, enums and flags. */
internal class KotlinStampPartner : StampPartner {
    override fun nextDate(value: LocalDate): LocalDate = KotlinCases.follow(KotlinStampCases.dates, value)
    override fun nextTime(value: LocalTime): LocalTime = KotlinCases.follow(KotlinStampCases.times, value)

    override fun nextTimestamp(value: Instant): Instant = KotlinCases.follow(KotlinStampCases.timestamps, value)

    override fun nextDuration(value: Duration): Duration = KotlinCases.follow(KotlinStampCases.durations, value)

    override fun nextUuid(value: UUID): UUID = KotlinCases.follow(KotlinStampCases.uuids, value)

    override fun nextLevel(value: Level): Level = KotlinCases.follow(KotlinStampCases.levels, value)

    override fun nextAccess(value: Access): Access = KotlinCases.follow(KotlinStampCases.accesses, value)

    override fun nextBadge(value: Badge): Badge = KotlinCases.follow(KotlinStampCases.badges, value)

    override fun reversedBadges(value: List<Badge>): List<Badge> = value.reversed()

    override fun echoDate(value: LocalDate): LocalDate = value
    override fun echoTime(value: LocalTime): LocalTime = value

    override fun echoTimestamp(value: Instant): Instant = value

    override fun echoDuration(value: Duration): Duration = value

    override fun echoUuid(value: UUID): UUID = value

    override fun echoLevel(value: Level): Level = value

    override fun echoAccess(value: Access): Access = value

    override fun distantDate(): LocalDate = KotlinStampCases.distantDate

    override fun unknownLevel(): Level = KotlinStampCases.unknownLevel()

    override fun unknownAccess(): Access = KotlinStampCases.unknownAccess
}
