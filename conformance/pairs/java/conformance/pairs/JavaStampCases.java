package conformance.pairs;

import conformance.pairs.JavaCases.Case;
import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.time.LocalTime;
import java.util.Arrays;
import java.util.List;
import java.util.UUID;

/** The dates, times, identifiers, enums and flags of Java. */
final class JavaStampCases {
    static final List<Case<LocalDate>> DATES = List.of(new Case<>("time-uuid.date.calendar", LocalDate.of(2024, 2, 29)), new Case<>("time-uuid.date.timezone-independence", LocalDate.of(9999, 12, 31)));
    static final List<Case<LocalTime>> TIMES = List.of(new Case<>("time-uuid.time.time-of-day", LocalTime.of(9, 30)), new Case<>("time-uuid.time.end-of-day", LocalTime.parse("23:59:59.999999")));
    static final List<Case<Instant>> TIMESTAMPS = List.of(new Case<>("time-uuid.timestamp.utc-instant", Instant.parse("2001-09-09T01:46:40Z")), new Case<>("time-uuid.timestamp.precision", Instant.parse("1969-12-31T23:59:59.999Z")));
    static final List<Case<Duration>> DURATIONS = List.of(new Case<>("time-uuid.duration.precision", Duration.ofDays(2).plusNanos(1_000)), new Case<>("time-uuid.duration.negative", Duration.ofMillis(-1500).minusNanos(1_000)));
    static final List<Case<UUID>> UUIDS = List.of(new Case<>("", UUID.fromString("ffeeddcc-bbaa-4988-8766-554433221100")), new Case<>("time-uuid.uuid.canonical-bytes", UUID.fromString("00112233-4455-4677-8899-aabbccddeeff")));
    static final List<Case<Level>> LEVELS = List.of(new Case<>("", Level.LOW), new Case<>("", Level.MIDDLE), new Case<>("named-types.enum.members", Level.HIGH));
    static final List<Case<Access>> ACCESSES = List.of(new Case<>("", new Access(0)), new Case<>("", Access.BACK), new Case<>("named-types.flags.combined", Access.FRONT.or(Access.ROOF)));
    static final List<Case<Badge>> BADGES = List.of(new Case<>("", new Badge(Level.LOW, Access.FRONT.or(Access.ROOF))), new Case<>("", new Badge(Level.HIGH, new Access(0))));
    static final LocalDate DISTANT_DATE = LocalDate.of(10_000, 1, 1);

    static final Access UNKNOWN_ACCESS = new Access(4);

    private JavaStampCases() {}

    // An enum of Java holds its members alone, so nothing has the value that no member names.
    static Level unknownLevel() {
        return Arrays.stream(Level.values()).filter(level -> level.rawValue == 99).findFirst().orElseThrow();
    }
}
