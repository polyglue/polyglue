package conformance.pairs;

import java.util.List;
import polyglue.support.PolyGlueStatus;

/** Calls every operation of a stamp partner from Java and records each passed case. */
final class JavaStampConsumer {
    private final StampPartner partner;
    private final JavaRecorder recorder;

    JavaStampConsumer(StampPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        recorder.run(JavaStampCases.DATES, partner::nextDate, partner::echoDate);
        recorder.run(JavaStampCases.TIMES, partner::nextTime, partner::echoTime);
        recorder.run(JavaStampCases.TIMESTAMPS, partner::nextTimestamp, partner::echoTimestamp);
        recorder.run(JavaStampCases.DURATIONS, partner::nextDuration, partner::echoDuration);
        recorder.run(JavaStampCases.UUIDS, partner::nextUuid, partner::echoUuid);
        recorder.run(JavaStampCases.LEVELS, partner::nextLevel, partner::echoLevel);
        recorder.run(JavaStampCases.ACCESSES, partner::nextAccess, partner::echoAccess);
        verifyBadges();
        verifyRejections();
    }

    // Enums and flags travel as record fields and inside list elements.
    private void verifyBadges() {
        Badge low = JavaStampCases.BADGES.get(0).value();
        Badge high = JavaStampCases.BADGES.get(1).value();
        boolean fields = partner.nextBadge(low).equals(high);
        boolean elements = partner.reversedBadges(List.of(low, low, high)).equals(List.of(high, low, low));
        recorder.require(fields && elements, "named-types.enum.members", "record-and-collection");
        recorder.require(fields && elements, "named-types.flags.combined", "record-and-collection");
    }

    // A date outside its range never reaches the provider, neither does a flags value with an unknown bit, Java has no unknown enum value, and a provider that returns one fails its call.
    private void verifyRejections() {
        PolyGlueStatus sentDate = JavaRecorder.failure(() -> partner.echoDate(JavaStampCases.DISTANT_DATE));
        recorder.require(sentDate == PolyGlueStatus.InvalidArgument && JavaRecorder.failure(partner::distantDate) != PolyGlueStatus.Ok, "time-uuid.date.out-of-range", "invalid-values");
        recorder.require(JavaRecorder.failure(partner::unknownLevel) != PolyGlueStatus.Ok, "named-types.enum.unknown-value", "invalid-values");
        PolyGlueStatus sentAccess = JavaRecorder.failure(() -> partner.echoAccess(JavaStampCases.UNKNOWN_ACCESS));
        recorder.require(sentAccess == PolyGlueStatus.InvalidArgument && JavaRecorder.failure(partner::unknownAccess) != PolyGlueStatus.Ok, "named-types.flags.unknown-bits", "invalid-values");
    }
}
