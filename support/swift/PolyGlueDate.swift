// A calendar date without time or time zone, kept as days since 1970-01-01 within years 0001 to 9999 so that it never moves to another day.
public struct PolyGlueDate: Swift.Sendable, Swift.Hashable, Swift.Comparable {
    public static let minimumEpochDays: Swift.Int64 = -719_162
    public static let maximumEpochDays: Swift.Int64 = 2_932_896

    public let epochDays: Swift.Int64

    public init(epochDays: Swift.Int64) throws {
        guard epochDays >= Self.minimumEpochDays, epochDays <= Self.maximumEpochDays else {
            throw PolyGlueRuntimeError(.conversionFailed)
        }

        self.epochDays = epochDays
    }

    // Generated code gives a declared default its day, which the generator already checked. Any other caller takes the throwing initializer, because a day outside the range stops the program here.
    public init(uncheckedEpochDays: Swift.Int64) {
        precondition(uncheckedEpochDays >= Self.minimumEpochDays && uncheckedEpochDays <= Self.maximumEpochDays, "The day is outside the years 1 to 9999")
        self.epochDays = uncheckedEpochDays
    }

    // The proleptic Gregorian calendar maps the components to days through 400-year eras, so leap years such as 1900 and 2000 follow the calendar rules.
    public init(year: Swift.Int, month: Swift.Int, day: Swift.Int) throws {
        guard year >= 1, year <= 9999, month >= 1, month <= 12, day >= 1, day <= Self.daysIn(month: month, year: year) else {
            throw PolyGlueRuntimeError(.conversionFailed)
        }

        let shiftedYear = month <= 2 ? year - 1 : year
        let era = shiftedYear / 400
        let yearOfEra = shiftedYear - era * 400
        let shiftedMonth = month > 2 ? month - 3 : month + 9
        let dayOfYear = (153 * shiftedMonth + 2) / 5 + day - 1
        let dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear
        let days = era * 146_097 + dayOfEra - 719_468

        try self.init(epochDays: Swift.Int64(days))
    }

    public var year: Swift.Int {
        let (year, month, _) = components
        return month <= 2 ? year + 1 : year
    }

    public var month: Swift.Int {
        let (_, month, _) = components
        return month
    }

    public var day: Swift.Int {
        let (_, _, day) = components
        return day
    }

    public static func < (left: Self, right: Self) -> Swift.Bool {
        left.epochDays < right.epochDays
    }

    private var components: (Swift.Int, Swift.Int, Swift.Int) {
        let days = Swift.Int(epochDays) + 719_468
        let era = (days >= 0 ? days : days - 146_096) / 146_097
        let dayOfEra = days - era * 146_097
        let yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36_524 - dayOfEra / 146_096) / 365
        let dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100)
        let shiftedMonth = (5 * dayOfYear + 2) / 153
        let day = dayOfYear - (153 * shiftedMonth + 2) / 5 + 1
        let month = shiftedMonth < 10 ? shiftedMonth + 3 : shiftedMonth - 9

        return (yearOfEra + era * 400, month, day)
    }

    private static func daysIn(month: Swift.Int, year: Swift.Int) -> Swift.Int {
        switch month {
        case 2:
            return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) ? 29 : 28
        case 4, 6, 9, 11:
            return 30
        default:
            return 31
        }
    }
}
