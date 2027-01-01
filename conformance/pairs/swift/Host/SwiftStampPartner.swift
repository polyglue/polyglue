import Foundation
import Pairs

/// The partner that Swift implements for dates, times, identifiers, enums and flags.
final class SwiftStampPartner: StampPartner, Sendable {
    func nextDate(value: DateComponents) throws -> DateComponents {
        try SwiftStampCases.dates.follow(value)
    }

    func nextTime(value: DateComponents) throws -> DateComponents {
        try SwiftStampCases.times.follow(value)
    }

    func nextTimestamp(value: Date) throws -> Date {
        try SwiftStampCases.timestamps.follow(value)
    }

    func nextDuration(value: TimeInterval) throws -> TimeInterval {
        try SwiftStampCases.durations.follow(value)
    }

    func nextUuid(value: UUID) throws -> UUID {
        try SwiftStampCases.uuids.follow(value)
    }

    func nextLevel(value: Level) throws -> Level {
        try SwiftStampCases.levels.follow(value)
    }

    func nextAccess(value: Access) throws -> Access {
        try SwiftStampCases.accesses.follow(value)
    }

    func nextBadge(value: Badge) throws -> Badge {
        try SwiftStampCases.badges.follow(value)
    }

    func reversedBadges(value: [Badge]) -> [Badge] {
        value.reversed()
    }

    func echoDate(value: DateComponents) -> DateComponents {
        value
    }

    func echoTime(value: DateComponents) -> DateComponents {
        value
    }

    func echoTimestamp(value: Date) -> Date {
        value
    }

    func echoDuration(value: TimeInterval) -> TimeInterval {
        value
    }

    func echoUuid(value: UUID) -> UUID {
        value
    }

    func echoLevel(value: Level) -> Level {
        value
    }

    func echoAccess(value: Access) -> Access {
        value
    }

    func distantDate() -> DateComponents {
        SwiftStampCases.distantDate()
    }

    func unknownLevel() throws -> Level {
        try SwiftStampCases.unknownLevel()
    }

    func unknownAccess() -> Access {
        SwiftStampCases.unknownAccess
    }
}
