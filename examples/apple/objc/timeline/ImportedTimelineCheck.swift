import Foundation
import TimelineBindings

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
            print("Imported Swift variants and time passed")
        }
    }
}
