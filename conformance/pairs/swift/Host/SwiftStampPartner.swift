import Foundation
import Pairs

/// The partner that Swift implements for dates, times, identifiers, enums and flags.
final class SwiftStampPartner: StampPartner, Sendable {
    func nextDate(value: PolyGlueDate) throws -> PolyGlueDate {
        try SwiftStampCases.dates.follow(value)
    }

    func nextTimestamp(value: PolyGlueTimestamp) throws -> PolyGlueTimestamp {
        try SwiftStampCases.timestamps.follow(value)
    }

    func nextDuration(value: PolyGlueDuration) throws -> PolyGlueDuration {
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

    func echoDate(value: PolyGlueDate) -> PolyGlueDate {
        value
    }

    func echoTimestamp(value: PolyGlueTimestamp) -> PolyGlueTimestamp {
        value
    }

    func echoDuration(value: PolyGlueDuration) -> PolyGlueDuration {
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

    func distantDate() throws -> PolyGlueDate {
        try SwiftStampCases.distantDate()
    }

    func unknownLevel() throws -> Level {
        try SwiftStampCases.unknownLevel()
    }

    func unknownAccess() -> Access {
        SwiftStampCases.unknownAccess
    }
}
