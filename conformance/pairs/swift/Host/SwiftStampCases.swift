import Foundation
import Pairs

/// The dates, times, identifiers, enums and flags of Swift.
enum SwiftStampCases {
    static let dates = SwiftTable([("time-uuid.date.calendar", date(2024, 2, 29)), ("time-uuid.date.timezone-independence", date(9999, 12, 31))])
    static let timestamps = SwiftTable([("time-uuid.timestamp.utc-instant", PolyGlueTimestamp(microseconds: 1_000_000_000_000_000)), ("time-uuid.timestamp.precision", PolyGlueTimestamp(microseconds: -1))])
    static let durations = SwiftTable([("time-uuid.duration.precision", PolyGlueDuration(nanoseconds: 172_800_000_000_001)), ("time-uuid.duration.negative", PolyGlueDuration(nanoseconds: -1_500_000_001))])
    static let uuids = SwiftTable([("", uuid("ffeeddcc-bbaa-4988-8766-554433221100")), ("time-uuid.uuid.canonical-bytes", uuid("00112233-4455-4677-8899-aabbccddeeff"))])
    static let levels = SwiftTable([("", Level.low), ("", Level.middle), ("named-types.enum.members", Level.high)])
    static let accesses = SwiftTable([("", Access([])), ("", Access.back), ("named-types.flags.combined", [Access.front, Access.roof])])
    static let badges = SwiftTable([("", Badge(level: .low, access: [.front, .roof])), ("", Badge(level: .high, access: []))])
    static let unknownAccess = Access(rawValue: 4)

    // The year 9999 is the last one, so the day after it fails.
    static func distantDate() throws -> PolyGlueDate {
        try PolyGlueDate(epochDays: PolyGlueDate.maximumEpochDays + 1)
    }

    static func unknownLevel() throws -> Level {
        guard let level = Level(rawValue: 99) else {
            throw SwiftPairError("Swift has no level 99")
        }

        return level
    }

    private static func date(_ year: Int, _ month: Int, _ day: Int) -> PolyGlueDate {
        guard let value = try? PolyGlueDate(year: year, month: month, day: day) else {
            preconditionFailure("The date of a case is not valid")
        }

        return value
    }

    private static func uuid(_ text: String) -> UUID {
        guard let value = UUID(uuidString: text) else {
            preconditionFailure("The identifier of a case is not valid")
        }

        return value
    }
}
