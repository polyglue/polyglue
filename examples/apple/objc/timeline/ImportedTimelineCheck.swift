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

            guard let leap = ObjcDate(year: 2024, month: 2, day: 28), let next = ObjcDate(year: 2024, month: 2, day: 29) else {
                preconditionFailure("Valid dates were rejected")
            }

            let following = try timeline.nextDay(leap)
            precondition(following == next && ObjcDate(year: 2023, month: 2, day: 29) == nil)
            let shifted = try timeline.shift(ObjcTimestamp(microsecondsSinceEpoch: -1), by: ObjcDuration(nanoseconds: -1500))
            precondition(shifted.microsecondsSinceEpoch == -3)
            let verdict = Verdict(points: .success(4), note: .failure(Point(x: 3, y: 4)), history: [.success(1), .failure(.Busy)], pending: nil)
            let reviewed = try timeline.review(verdict)
            let settled = try timeline.settle(.success())
            precondition(reviewed.points == .success(5) && reviewed.history == [.failure(.Busy), .success(1)] && settled == "done")
            print("Imported Swift variants and time passed")
        }
    }
}
