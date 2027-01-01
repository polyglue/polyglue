import Foundation

extension Bridge {
    // Converts the native time values, which cross as whole numbers, to the types of  A value the other side cannot hold fails.
    package enum Times {
        private static let microsecondsPerDay: Int64 = 86_400_000_000
        private static let referenceMicroseconds: Double = 978_307_200_000_000

        // The day comes from the calendar fields, so the time zone of the components never moves it.
        package static func days(_ date: DateComponents) throws -> Int64 {
            guard let year = date.year, let month = date.month, let day = date.day, (1...9999).contains(year), (1...12).contains(month), day >= 1, day <= daysIn(month: month, year: year) else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            let shiftedYear = month <= 2 ? year - 1 : year
            let era = shiftedYear / 400
            let yearOfEra = shiftedYear - era * 400
            let shiftedMonth = month > 2 ? month - 3 : month + 9
            let dayOfYear = (153 * shiftedMonth + 2) / 5 + day - 1
            let dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear

            return Int64(era * 146_097 + dayOfEra - 719_468)
        }

        package static func date(_ days: Int64) throws -> DateComponents {
            guard days >= -719_162, days <= 2_932_896 else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            // The first valid day is 306 days after the start of the first era, so every quotient is positive.
            let shifted = Int(days) + 719_468
            let era = shifted / 146_097
            let dayOfEra = shifted - era * 146_097
            let yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36_524 - dayOfEra / 146_096) / 365
            let dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100)
            let shiftedMonth = (5 * dayOfYear + 2) / 153
            let day = dayOfYear - (153 * shiftedMonth + 2) / 5 + 1
            let month = shiftedMonth < 10 ? shiftedMonth + 3 : shiftedMonth - 9
            let year = yearOfEra + era * 400

            return DateComponents(year: month <= 2 ? year + 1 : year, month: month, day: day)
        }

        // Only the hour is required, so DateComponents(hour: 8, minute: 30) is half past eight.
        package static func microseconds(_ time: DateComponents) throws -> Int64 {
            let minute = time.minute ?? 0
            let second = time.second ?? 0
            let nanosecond = time.nanosecond ?? 0

            guard let hour = time.hour, (0...23).contains(hour), (0...59).contains(minute), (0...59).contains(second), (0...999_999_999).contains(nanosecond) else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            let seconds = Int64((hour * 60 + minute) * 60 + second)

            return seconds * 1_000_000 + Int64(nanosecond / 1000)
        }

        package static func time(_ microseconds: Int64) throws -> DateComponents {
            guard microseconds >= 0, microseconds < microsecondsPerDay else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            let seconds = Int(microseconds / 1_000_000)
            let nanosecond = Int(microseconds % 1_000_000) * 1000

            return DateComponents(hour: seconds / 3600, minute: seconds / 60 % 60, second: seconds % 60, nanosecond: nanosecond)
        }

        // A Date keeps seconds since 2001 in a Double, so each side takes the nearest microsecond. An instant from 1865 to 2137 survives both conversions.
        package static func microseconds(since1970 date: Foundation.Date) throws -> Int64 {
            try whole((date.timeIntervalSinceReferenceDate * 1_000_000).rounded() + referenceMicroseconds)
        }

        package static func instant(_ microseconds: Int64) -> Foundation.Date {
            Foundation.Date(timeIntervalSinceReferenceDate: (Double(microseconds) - referenceMicroseconds) / 1_000_000)
        }

        package static func nanoseconds(_ interval: TimeInterval) throws -> Int64 {
            try whole((interval * 1_000_000_000).rounded())
        }

        package static func interval(_ nanoseconds: Int64) -> TimeInterval {
            Double(nanoseconds) / 1_000_000_000
        }

        private static func whole(_ value: Double) throws -> Int64 {
            guard let whole = Int64(exactly: value) else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            return whole
        }

        private static func daysIn(month: Int, year: Int) -> Int {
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
}
