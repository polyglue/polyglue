package conformance.pairs;

import java.time.Duration;
import java.time.Instant;
import java.time.LocalDate;
import java.time.LocalTime;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.UUID;

/** The partner that Java implements for dates, times, identifiers, enums and flags. */
final class JavaStampPartner implements StampPartner {
    @Override
    public LocalDate nextDate(LocalDate value) {
        return JavaCases.follow(JavaStampCases.DATES, value);
    }

    @Override
    public LocalTime nextTime(LocalTime value) {
        return JavaCases.follow(JavaStampCases.TIMES, value);
    }

    @Override
    public Instant nextTimestamp(Instant value) {
        return JavaCases.follow(JavaStampCases.TIMESTAMPS, value);
    }

    @Override
    public Duration nextDuration(Duration value) {
        return JavaCases.follow(JavaStampCases.DURATIONS, value);
    }

    @Override
    public UUID nextUuid(UUID value) {
        return JavaCases.follow(JavaStampCases.UUIDS, value);
    }

    @Override
    public Level nextLevel(Level value) {
        return JavaCases.follow(JavaStampCases.LEVELS, value);
    }

    @Override
    public Access nextAccess(Access value) {
        return JavaCases.follow(JavaStampCases.ACCESSES, value);
    }

    @Override
    public Badge nextBadge(Badge value) {
        return JavaCases.follow(JavaStampCases.BADGES, value);
    }

    @Override
    public List<Badge> reversedBadges(List<Badge> value) {
        List<Badge> reversed = new ArrayList<>(value);
        Collections.reverse(reversed);
        return reversed;
    }

    @Override
    public LocalDate echoDate(LocalDate value) {
        return value;
    }

    @Override
    public LocalTime echoTime(LocalTime value) {
        return value;
    }

    @Override
    public Instant echoTimestamp(Instant value) {
        return value;
    }

    @Override
    public Duration echoDuration(Duration value) {
        return value;
    }

    @Override
    public UUID echoUuid(UUID value) {
        return value;
    }

    @Override
    public Level echoLevel(Level value) {
        return value;
    }

    @Override
    public Access echoAccess(Access value) {
        return value;
    }

    @Override
    public LocalDate distantDate() {
        return JavaStampCases.DISTANT_DATE;
    }

    @Override
    public Level unknownLevel() {
        return JavaStampCases.unknownLevel();
    }

    @Override
    public Access unknownAccess() {
        return JavaStampCases.UNKNOWN_ACCESS;
    }
}
