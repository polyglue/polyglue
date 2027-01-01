import Foundation
import Pairs

/// The dates, times, identifiers, enums and flags of Swift.
enum SwiftStampCases {
    static let dates = SwiftTable([("time-uuid.date.calendar", date(2024, 2, 29)), ("time-uuid.date.timezone-independence", date(9999, 12, 31))])
    static let times = SwiftTable([("time-uuid.time.time-of-day", time(9, 30)), ("time-uuid.time.end-of-day", time(23, 59, 59, 999_999))])
    static let timestamps = SwiftTable([("time-uuid.timestamp.utc-instant", Date(timeIntervalSince1970: 1_000_000_000)), ("time-uuid.timestamp.precision", Date(timeIntervalSince1970: -0.001))])
    static let durations = SwiftTable([("time-uuid.duration.precision", 172_800.000_001), ("time-uuid.duration.negative", -1.500_001)])
    static let uuids = SwiftTable([("", uuid("ffeeddcc-bbaa-4988-8766-554433221100")), ("time-uuid.uuid.canonical-bytes", uuid("00112233-4455-4677-8899-aabbccddeeff"))])
    static let levels = SwiftTable([("", Level.low), ("", Level.middle), ("named-types.enum.members", Level.high)])
    static let accesses = SwiftTable([("", Access([])), ("", Access.back), ("named-types.flags.combined", [Access.front, Access.roof])])
    static let badges = SwiftTable([("", Badge(level: .low, access: [.front, .roof])), ("", Badge(level: .high, access: []))])
    static let unknownAccess = Access(rawValue: 4)

    // The year 9999 is the last one, so the day after it fails.
    static func distantDate() -> DateComponents {
        date(10_000, 1, 1)
    }

    static func unknownLevel() throws -> Level {
        guard let level = Level(rawValue: 99) else {
            throw SwiftPairError("Swift has no level 99")
        }

        return level
    }

    private static func date(_ year: Int, _ month: Int, _ day: Int) -> DateComponents {
        DateComponents(year: year, month: month, day: day)
    }

    private static func time(_ hour: Int, _ minute: Int, _ second: Int = 0, _ microsecond: Int = 0) -> DateComponents {
        DateComponents(hour: hour, minute: minute, second: second, nanosecond: microsecond * 1000)
    }

    private static func uuid(_ text: String) -> UUID {
        guard let value = UUID(uuidString: text) else {
            preconditionFailure("The identifier of a case is not valid")
        }

        return value
    }
}
