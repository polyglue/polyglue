package conformance.pairs.kotlin

import conformance.pairs.Access
import conformance.pairs.Level
import polyglue.support.PolyGlueStatus

/** Calls every operation of a stamp partner from Kotlin and records each passed case. */
internal class KotlinStampConsumer(private val partner: StampPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify() {
        recorder.run(KotlinStampCases.dates, partner::nextDate, partner::echoDate)
        recorder.run(KotlinStampCases.timestamps, partner::nextTimestamp, partner::echoTimestamp)
        recorder.run(KotlinStampCases.durations, partner::nextDuration, partner::echoDuration)
        recorder.run(KotlinStampCases.uuids, partner::nextUuid, partner::echoUuid)
        recorder.run(KotlinStampCases.levels, partner::nextLevel, partner::echoLevel)
        recorder.run(KotlinStampCases.accesses, partner::nextAccess, partner::echoAccess)
        verifyBadges()
        verifyRejections()
    }

    // Enums and flags travel as record fields and inside list elements.
    private fun verifyBadges() {
        val (low, high) = KotlinStampCases.badges.map { it.second }
        val fields = partner.nextBadge(low) == high
        val elements = partner.reversedBadges(listOf(low, low, high)) == listOf(high, low, low)
        recorder.require(fields && elements, "named-types.enum.members", "record-and-collection")
        recorder.require(fields && elements, "named-types.flags.combined", "record-and-collection")
    }

    // A date outside its range never reaches the provider, Kotlin cannot build an unknown enum or flags value, and a provider that returns one fails its call.
    private fun verifyRejections() {
        val sentDate = recorder.failure { partner.echoDate(KotlinStampCases.distantDate) }
        recorder.require(sentDate == PolyGlueStatus.InvalidArgument && recorder.failure { partner.distantDate() } != PolyGlueStatus.Ok, "time-uuid.date.out-of-range", "invalid-values")
        val builtLevel = recorder.failure { Level.fromRawValue(99) }
        recorder.require(builtLevel == PolyGlueStatus.InvalidArgument && recorder.failure { partner.unknownLevel() } != PolyGlueStatus.Ok, "named-types.enum.unknown-value", "invalid-values")
        val builtAccess = recorder.failure { Access.fromBits(4) }
        recorder.require(builtAccess == PolyGlueStatus.InvalidArgument && recorder.failure { partner.unknownAccess() } != PolyGlueStatus.Ok, "named-types.flags.unknown-bits", "invalid-values")
    }
}
