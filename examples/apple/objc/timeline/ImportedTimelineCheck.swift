import Foundation
import Timeline

@main
struct ImportedTimelineCheck {
    static func main() throws {
        try autoreleasepool {
            let timeline = try Timeline.create()
            let count = try timeline.echo(Entry.count(41))
            precondition(count.tag == .count && count.count == 42)
            let note = try timeline.echo(.note("Olá"))
            let level = try timeline.flip(.off())
            precondition(note.note == "Olá!" && level == Flag.level(1))

            let following = try timeline.nextDay(DateComponents(year: 2024, month: 2, day: 28))
            precondition(following == DateComponents(year: 2024, month: 2, day: 29))
            let refused = try? timeline.nextDay(DateComponents(year: 2023, month: 2, day: 29))
            precondition(refused == nil)
            let shifted = try timeline.shift(Date(timeIntervalSince1970: 1.5), by: -0.25)
            precondition(shifted == Date(timeIntervalSince1970: 1.25))
            let snoozed = try timeline.snooze(DateComponents(hour: 23, minute: 50), by: 900)
            precondition(snoozed == DateComponents(hour: 0, minute: 5, second: 0, nanosecond: 0))
            var passed: TimeInterval = 0
            try timeline.span(shifted, to: Date(timeIntervalSince1970: 2), result: &passed)
            precondition(passed == 0.75)
            let verdict = Verdict(points: .success(4), note: .failure(Point(x: 3, y: 4)), history: [.success(1), .failure(NSNumber(value: Mood.busy.rawValue))], pending: nil)
            let reviewed = try timeline.review(verdict)
            let settled = try timeline.settle(.success(nil))
            precondition(reviewed.points == .success(5) && reviewed.history == [.failure(NSNumber(value: Mood.busy.rawValue)), .success(1)] && settled == "done")
            print("Imported Swift variants and time passed")
        }
    }
}
