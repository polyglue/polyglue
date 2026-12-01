import Foundation
import Synchronization
import TimelineBindings

final class SwiftListener: Listener, Sendable {
    let heardDays = Mutex<[PolyGlueDate]>([])

    func heard(reply: Reply, day: PolyGlueDate) throws -> Int32 {
        heardDays.withLock { $0.append(day) }

        guard case .found(let person) = reply else {
            return -1
        }

        return Int32(person.age)
    }
}

@main
struct TimelineCheck {
    // Variants, camelCase enum and flags members, dates, timestamps and durations cross between Swift and C++ in both directions.
    static func main() async throws {
        try checkWrappers()

        let timeline = try Timeline.create()
        try checkVariants(timeline)
        try checkTemporal(timeline)
        try checkListener(timeline)

        try Timeline.installScheduler()
        let scheduler = try ServiceRegistry.get(Scheduler.self)
        let day = try PolyGlueDate(year: 1970, month: 1, day: 1)
        let later = try await scheduler.later(day: day, by: try PolyGlueDuration(.seconds(3 * 86_400)))
        precondition(isCount(later, 3))
        print("Swift timeline passed")
    }

    static func checkWrappers() throws {
        let leap = try PolyGlueDate(year: 2000, month: 2, day: 29)
        precondition(leap.year == 2000 && leap.month == 2 && leap.day == 29 && leap.epochDays == 11_016)
        let eve = try PolyGlueDate(epochDays: -1)
        let first = try PolyGlueDate(year: 1, month: 1, day: 1)
        let last = try PolyGlueDate(year: 9999, month: 12, day: 31)
        precondition(eve.year == 1969 && eve.month == 12 && eve.day == 31)
        precondition(first.epochDays == PolyGlueDate.minimumEpochDays && last.epochDays == PolyGlueDate.maximumEpochDays)
        try expect(.conversionFailed) { _ = try PolyGlueDate(year: 1900, month: 2, day: 29) }
        try expect(.conversionFailed) { _ = try PolyGlueDate(year: 2023, month: 13, day: 1) }
        try expect(.conversionFailed) { _ = try PolyGlueDate(epochDays: PolyGlueDate.maximumEpochDays + 1) }

        // An instant one microsecond before the epoch floors into 1969, and a Date finer than a microsecond is rejected instead of rounded.
        let before = try PolyGlueTimestamp(Date(timeIntervalSince1970: -0.000001))
        precondition(before.microseconds == -1 && before.date == Date(timeIntervalSince1970: -0.000001))
        try expect(.precisionLoss) { _ = try PolyGlueTimestamp(Date(timeIntervalSince1970: 0.0000001)) }

        let negative = try PolyGlueDuration(.milliseconds(-1500))
        precondition(negative.nanoseconds == -1_500_000_000)
        precondition(PolyGlueDuration(nanoseconds: .max).duration == .nanoseconds(Int64.max))
        try expect(.precisionLoss) { _ = try PolyGlueDuration(Duration(secondsComponent: 0, attosecondsComponent: 1)) }
        try expect(.conversionFailed) { _ = try PolyGlueDuration(.seconds(Int64.max)) }
    }

    static func checkVariants(_ timeline: Timeline) throws {
        guard case .found(let person) = try timeline.lookup(id: 1), person.name == "Ana", person.age == 31 else {
            preconditionFailure("found")
        }

        guard case .missing("nobody") = try timeline.lookup(id: 2), case .count(-7) = try timeline.lookup(id: 3), case .nothing = try timeline.lookup(id: 4) else {
            preconditionFailure("cases")
        }

        guard case .off = try timeline.toggle(signal: .on), case .on = try timeline.toggle(signal: .off), case .level(8) = try timeline.toggle(signal: .level(7)) else {
            preconditionFailure("signal")
        }

        let history = try timeline.history()
        precondition(history.count == 4 && isCount(history[2], -7))
        guard case .missing("x") = try timeline.first(replies: [.missing("x"), .nothing]) else {
            preconditionFailure("first")
        }

        let none = try timeline.first(replies: [])
        precondition(none == nil)
    }

    static func checkTemporal(_ timeline: Timeline) throws {
        let next = try timeline.next(day: try PolyGlueDate(year: 1900, month: 2, day: 28))
        precondition(next.year == 1900 && next.month == 3 && next.day == 1)
        let epoch = try timeline.next(day: PolyGlueDate(year: 1969, month: 12, day: 31))
        precondition(epoch.epochDays == 0)

        // The last representable date has no next day, so the C++ result is rejected as an invalid descriptor instead of becoming year 10000.
        try expect(.invalidDescriptor) { _ = try timeline.next(day: PolyGlueDate(year: 9999, month: 12, day: 31)) }

        let shifted = try timeline.shift(at: PolyGlueTimestamp(microseconds: -1), by: PolyGlueDuration(nanoseconds: 2_000))
        precondition(shifted.microseconds == 1)

        // A uuid keeps its 16 network-order bytes, and an invalid text form fails at the Swift boundary before anything crosses.
        guard let low = UUID(uuidString: "00000000-0000-4000-8000-0000000000ff"), let high = UUID(uuidString: "FF000000-0000-4000-8000-000000000001") else {
            preconditionFailure("The uuid fixtures parse")
        }

        let newest = try timeline.newest(ids: [low, high], id: low)
        precondition(newest == high && newest.uuid.0 == 0xff && newest.uuid.15 == 0x01)
        precondition(UUID(uuidString: "ff000000-0000-4000-8000-00000000000g") == nil)

        let event = Event(day: try PolyGlueDate(year: 2024, month: 3, day: 10), at: PolyGlueTimestamp(microseconds: .min), length: PolyGlueDuration(nanoseconds: .max), reminder: PolyGlueTimestamp(microseconds: .max), reply: .found(Person(name: "Bia", age: 9)), signal: .level(255))
        let copy = try timeline.echo(event: event)
        precondition(copy.day == event.day && copy.at == event.at && copy.length == event.length && copy.reminder == event.reminder)
        precondition(copy.mood == .busy && copy.access == .write && event.access.contains(.write) && !copy.access.contains(.read))

        guard case .found(let person) = copy.reply, person.name == "Bia", case .level(255) = copy.signal else {
            preconditionFailure("echo")
        }
    }

    static func checkListener(_ timeline: Timeline) throws {
        let listener = SwiftListener()
        let age = try timeline.notify(listener: listener, reply: .found(Person(name: "Caio", age: 42)))
        let nobody = try timeline.notify(listener: listener, reply: .nothing)
        let leapDay = try PolyGlueDate(year: 2024, month: 2, day: 29)
        precondition(age == 42 && nobody == -1)
        precondition(listener.heardDays.withLock { $0 } == [leapDay, leapDay])
    }

    static func isCount(_ reply: Reply, _ expected: Int32) -> Bool {
        guard case .count(let value) = reply else {
            return false
        }

        return value == expected
    }

    static func expect(_ status: PolyGlueStatus, _ body: () throws -> Void) throws {
        do {
            try body()
            preconditionFailure("Expected \(status)")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == status, "Expected \(status), got \(error.status)")
        }
    }
}
