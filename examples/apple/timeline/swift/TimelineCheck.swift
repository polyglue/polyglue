import Foundation
import PolyGlue
import Synchronization
import Timeline

final class SwiftAttendee: Attendee, Sendable {
    let heardDays = Mutex<[DateComponents]>([])

    func heard(reply: Reply, day: DateComponents) throws -> Int32 {
        heardDays.withLock { $0.append(day) }

        guard case .found(let person) = reply else {
            return -1
        }

        return Int32(person.age)
    }

    // The attendee keeps the verdict but records why the review is not done as the pending outcome.
    func judge(verdict: Verdict, done: Result<Void, Person>) throws -> Verdict {
        Verdict(points: verdict.points, note: verdict.note, history: verdict.history, pending: done)
    }

    // Answers later with the guest who arrived last.
    func greet(group: [Guest]) async throws -> Guest? {
        group.last
    }

    // An invited guest gets seat 3, and any other entry stays open.
    func seat(entry: Entry) throws -> Entry {
        guard case .invited(let guest) = entry else {
            return .open
        }

        return .seated(Pass(guest: guest, seat: 3))
    }

    func plan(agenda: Agenda) throws -> Agenda {
        Agenda(days: agenda.days.reversed(), starts: agenda.starts.reversed(), lengths: agenda.lengths.reversed(), ids: agenda.ids.reversed(), groups: agenda.groups.reversed(), tables: agenda.tables.reversed())
    }
}

@main
struct TimelineCheck {
    // Variants, camelCase enum and flags members, dates, timestamps and durations cross between Swift and C++ in both directions.
    static func main() async throws {
        let timeline = try Timeline.create()
        try checkVariants(timeline)
        try checkTemporal(timeline)
        try checkAttendee(timeline)

        let planner = try Planner.shared()
        let reminder = try await Planner.remind(note: "standup", minutes: 5)
        precondition(reminder == "standup in 5 minutes", "Swift awaits a static async C++ operation")

        do {
            _ = try await Planner.remind(note: "standup", minutes: 0)
            preconditionFailure("A static async operation fails when the C++ side refuses it")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidArgument && error.details?.message == "minutes must be positive", "A failed static async operation keeps its status and message")
        }
        let day = DateComponents(year: 1970, month: 1, day: 1)
        let later = try await planner.later(day: day, by: 3 * 86_400)
        precondition(isCount(later, 3))

        // An async operation takes a record and a list holding results and completes with a list of results.
        let ranked = try await planner.rank(verdict: Verdict(points: .failure(.calm), note: .success("ok"), history: [], pending: .success(())), scores: [.success(1), .failure(.busy)])
        guard ranked.count == 3, case .failure(.calm) = ranked[0], case .failure(.busy) = ranked[1], case .success(1) = ranked[2] else {
            preconditionFailure("An async list of results keeps every outcome")
        }

        let photo = try await planner.develop(photo: try PolyGlueData.copy(Foundation.Data([1, 2, 3])))
        let developedPhoto = try photo.bytes()
        precondition(developedPhoto == Foundation.Data([2, 3]), "An async C++ operation takes and returns a DataRef")
        let album = try await planner.album(proof: Proof(photo: try PolyGlueData.copy(Foundation.Data([4, 5, 6])), caption: "noon"))
        let albumBytes = try album.map { try $0.photo.bytes() }
        precondition(album.count == 2 && album[1].caption == "noon copy" && albumBytes == [Foundation.Data([4, 5, 6]), Foundation.Data([5, 6])], "An async C++ operation takes and returns DataRef values inside records and lists")

        let usher = try timeline.invite(name: "Eva")
        let seatedEntry = try await planner.seat(group: [try timeline.invite(name: "Ivo"), usher], pass: Pass(guest: usher, seat: 4))
        guard case .seated(let seatedPass) = seatedEntry, seatedPass.seat == 4, try seatedPass.guest.name() == "Ivo" else {
            preconditionFailure("Guests cross inside a list, a record and a variant of an async operation")
        }
        print("Swift timeline passed")
    }

    // Dates, instants and durations are the types of Foundation, and a value that C++ cannot hold fails before the call.
    static func checkLimits(_ timeline: Timeline) throws {
        let january = DateComponents(year: 2024, month: 1, day: 1)

        for day in [DateComponents(year: 1900, month: 2, day: 29), DateComponents(year: 2023, month: 13, day: 1), DateComponents(year: 10_000, month: 1, day: 1), DateComponents(year: 2024, month: 1)] {
            try expect(.conversionFailed) { _ = try timeline.next(day: day) }
        }

        // Only the calendar fields count, so a time zone never moves the day.
        var zoned = january
        zoned.timeZone = TimeZone(secondsFromGMT: -43_200)
        zoned.hour = 23
        let second = try timeline.next(day: zoned)
        precondition(second == DateComponents(year: 2024, month: 1, day: 2))

        for seconds in [1e300, .nan, .infinity] {
            try expect(.conversionFailed) { _ = try timeline.shift(at: Date(timeIntervalSince1970: seconds), by: 0) }
            try expect(.conversionFailed) { _ = try timeline.shift(at: Date(timeIntervalSince1970: 0), by: seconds) }
        }

        // Most readings of the clock are not whole microseconds, and every one of them crosses to the nearest one. A value that crossed once keeps its exact value, from 1865 to 2137.
        for seconds in stride(from: -3_310_000_000.0, to: 5_270_000_000, by: 7_919_000.123_457) {
            let instant = Date(timeIntervalSince1970: seconds)
            let crossed = try timeline.shift(at: instant, by: 0)
            let again = try timeline.shift(at: crossed, by: 0)
            precondition(abs(crossed.timeIntervalSince(instant)) < 0.000001 && again == crossed)
        }

        let earlier = try timeline.shift(at: Date(timeIntervalSince1970: 10), by: -1.003)
        precondition(earlier == Date(timeIntervalSince1970: 8.997))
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
        try checkLimits(timeline)
        let next = try timeline.next(day: DateComponents(year: 1900, month: 2, day: 28))
        precondition(next == DateComponents(year: 1900, month: 3, day: 1))
        let epoch = try timeline.next(day: DateComponents(year: 1969, month: 12, day: 31))
        precondition(epoch == DateComponents(year: 1970, month: 1, day: 1))

        // The last representable date has no next day, so the C++ result is rejected as an invalid descriptor instead of becoming year 10000.
        try expect(.invalidDescriptor) { _ = try timeline.next(day: DateComponents(year: 9999, month: 12, day: 31)) }

        let shifted = try timeline.shift(at: Date(timeIntervalSince1970: -0.000001), by: 0.000002)
        precondition(shifted == Date(timeIntervalSince1970: 0.000001))

        // A uuid keeps its 16 network-order bytes, and an invalid text form fails at the Swift boundary before anything crosses.
        guard let low = UUID(uuidString: "00000000-0000-4000-8000-0000000000ff"), let high = UUID(uuidString: "FF000000-0000-4000-8000-000000000001") else {
            preconditionFailure("The uuid fixtures parse")
        }

        let newest = try timeline.newest(ids: [low, high], id: low)
        precondition(newest == high && newest.uuid.0 == 0xff && newest.uuid.15 == 0x01)
        precondition(UUID(uuidString: "ff000000-0000-4000-8000-00000000000g") == nil)

        // Lists of dates, instants, durations, uuid values, sets and maps keep every element in order, and a list keeps duplicate ids.
        let agenda = Agenda(days: [DateComponents(year: 1, month: 1, day: 1), DateComponents(year: 9999, month: 12, day: 31)], starts: [Date(timeIntervalSince1970: -3_000_000_000)], lengths: [-0.000000007, 8_000_000], ids: [low, high, low], groups: [["oak"], []], tables: [["oak": 2], [:]])
        let reversed = try timeline.reverse(agenda: agenda)
        precondition(reversed.days == agenda.days.reversed() && reversed.starts == agenda.starts && reversed.lengths == agenda.lengths.reversed())
        precondition(reversed.ids == [low, high, low] && reversed.groups == [[], ["oak"]] && reversed.tables == [[:], ["oak": 2]])

        try checkVerdicts(timeline)

        // C++ hands the same lists to a Swift attendee, and the Swift result crosses back unchanged.
        let planned = try timeline.consult(attendee: SwiftAttendee(), agenda: agenda)
        precondition(planned.days == reversed.days && planned.starts == reversed.starts && planned.lengths == reversed.lengths && planned.ids == reversed.ids && planned.groups == reversed.groups && planned.tables == reversed.tables)

        let event = Event(day: DateComponents(year: 2024, month: 3, day: 10), at: Date(timeIntervalSince1970: -0.25), length: 5400.5, reminder: Date(timeIntervalSince1970: 5_000_000_000), reply: .found(Person(name: "Bia", age: 9)), signal: .level(255))
        let copy = try timeline.echo(event: event)
        precondition(copy.day == event.day && copy.at == event.at && copy.length == event.length && copy.reminder == event.reminder)
        precondition(copy.mood == .busy && copy.sharing == .write && event.sharing.contains(.write) && !copy.sharing.contains(.read))

        guard case .found(let person) = copy.reply, person.name == "Bia", case .level(255) = copy.signal else {
            preconditionFailure("echo")
        }
    }

    // Results cross inside records, optionals and lists and as parameters, in both directions.
    static func checkVerdicts(_ timeline: Timeline) throws {
        let verdict = Verdict(points: .success(4), note: .failure(Person(name: "Ana", age: 3)), history: [.success(1), .failure(.busy)], pending: nil)
        let reviewed = try timeline.review(verdict: verdict)
        guard case .success(5) = reviewed.points, case .failure(let person) = reviewed.note, person.name == "Ana", reviewed.pending == nil else {
            preconditionFailure("A reviewed verdict keeps its failures and updates its successes")
        }

        guard reviewed.history.count == 2, case .failure(.busy) = reviewed.history[0], case .success(1) = reviewed.history[1] else {
            preconditionFailure("A list of results keeps every outcome")
        }

        let steps = try timeline.repeat(step: .success(1 << 40))
        guard steps.count == 2, case .success(1 << 40) = steps[1], case .failure(.busy)? = try timeline.repeat(step: .failure(.busy)).first, try timeline.repeat(step: nil).isEmpty else {
            preconditionFailure("A result that only an optional and a list hold crosses both ways")
        }

        guard case .success(6)? = try timeline.pick(score: .success(3)), case .failure(.calm)? = try timeline.pick(score: .failure(.calm)), try timeline.pick(score: nil) == nil else {
            preconditionFailure("An optional result crosses both ways")
        }

        let settled = try timeline.settle(done: .success(()))
        let refused = try timeline.settle(done: .failure(Person(name: "Lia", age: 1)))
        precondition(settled == "done" && refused == "Lia")

        let asked = try timeline.ask(attendee: SwiftAttendee(), verdict: verdict)
        guard case .failure(let reason)? = asked.pending, reason.name == "Rui", case .success(4) = asked.points else {
            preconditionFailure("C++ passes results to a Swift attendee and receives its verdict")
        }
    }

    static func checkAttendee(_ timeline: Timeline) throws {
        let attendee = SwiftAttendee()
        let age = try timeline.notify(attendee: attendee, reply: .found(Person(name: "Caio", age: 42)))
        let nobody = try timeline.notify(attendee: attendee, reply: .nothing)
        let leapDay = DateComponents(year: 2024, month: 2, day: 29)
        precondition(age == 42 && nobody == -1)
        precondition(attendee.heardDays.withLock { $0 } == [leapDay, leapDay])

        let seated = try timeline.admit(entry: .invited(try timeline.invite(name: "Ana")))
        guard case .seated(let pass) = seated, pass.seat == 7, try pass.guest.name() == "Ana" else {
            preconditionFailure("A variant case holds a record with a C++ reference")
        }
        guard case .invited(let guest) = try timeline.admit(entry: seated), try guest.name() == "Ana", case .invited(let made) = try timeline.admit(entry: .open), try made.name() == "Bia" else {
            preconditionFailure("Variant cases with references cross both ways")
        }
        guard case .plus(let plus?) = try timeline.admit(entry: .group([try timeline.invite(name: "Rui"), try timeline.invite(name: "Lia")])), try plus.name() == "Lia" else {
            preconditionFailure("A list case brings its last guest back as an optional case")
        }
        guard case .group(let group) = try timeline.admit(entry: .plus(plus)), try group.map({ try $0.name() }) == ["Lia", "Bia"], case .group(let alone) = try timeline.admit(entry: .plus(nil)), alone.count == 1, case .plus(nil) = try timeline.admit(entry: .group([])) else {
            preconditionFailure("Variant cases with an optional and a list of references cross both ways")
        }

        guard case .tiers(let tiers) = try timeline.admit(entry: .board(["front": try timeline.invite(name: "Ivo")])), try tiers.first?.first?.name() == "Ivo", case .board(let board) = try timeline.admit(entry: .tiers(tiers + [[try timeline.invite(name: "Ola")]])), try board["Ola"]?.name() == "Ola", board.count == 2 else {
            preconditionFailure("Variant cases with a map and nested lists of references cross both ways")
        }

        guard case .pick(.success(let pickedGuest)) = try timeline.admit(entry: .pick(.success(try timeline.invite(name: "Uma")))), try pickedGuest.name() == "Uma", case .pick(.failure("late in C++")) = try timeline.admit(entry: .pick(.failure("late"))) else {
            preconditionFailure("Variant cases with a result cross both ways")
        }

        guard case .shot(let shot) = try timeline.frame(frame: .shot(try PolyGlueData.copy(Foundation.Data([5, 6])))), try shot.bytes() == Foundation.Data([5, 6]), case .roll(let roll) = try timeline.frame(frame: .roll([try PolyGlueData.copy(Foundation.Data([7]))])), try roll.first?.bytes() == Foundation.Data([7]) else {
            preconditionFailure("Variant cases with a DataRef cross both ways")
        }

        let ushered = try timeline.usher(attendee: attendee)
        precondition(ushered == "Rui:3")
        let welcomed = try timeline.welcome(attendee: attendee, name: "Noa")
        precondition(welcomed == "Noa", "C++ awaits a Swift async operation that takes and returns guests inside values")

        let retoucher = SwiftRetoucher()
        let retouched = try timeline.retouch(retoucher: retoucher)
        precondition(retouched == "6:111213:78", "A Swift implementation reads and writes lent views and hands C++ a DataRef")
        let pinned = try retoucher.pinned.withLock { try $0?.bytes() }
        precondition(pinned == Foundation.Data([11, 12, 13]), "A Swift implementation keeps a DataRef after its call")
        let mountedPhoto = Mutex<PolyGlueData?>(nil)
        let framed = try timeline.frame(retoucher: retoucher) { proof in
            mountedPhoto.withLock { $0 = proof.photo }
            return Proof(photo: try PolyGlueData.copy(Foundation.Data([7])), caption: proof.caption + " mounted")
        }
        let framedPhoto = try retoucher.framed.withLock { try $0?.bytes() }
        let mountedBytes = try mountedPhoto.withLock { try $0?.bytes() }
        precondition(framed == "dawn framed:67|dusk mounted:7", "A Swift implementation and closure receive and return a DataRef inside a record")
        let collected = try timeline.collect(retoucher: retoucher)
        precondition(collected == "321|6", "A Swift implementation receives and returns a DataRef inside a list, an optional and a result")
        let keptBytes = try retoucher.kept.withLock { try $0.map { try $0.bytes() } }
        precondition(keptBytes == [Foundation.Data([1]), Foundation.Data([2]), Foundation.Data([3])], "A Swift implementation keeps a DataRef from a list and a result after the call")
        let catalog = try timeline.catalog(retoucher: retoucher)
        let shelvedBytes = try retoucher.kept.withLock { try $0.last?.bytes() }
        precondition(catalog == "dawn:5|noon:7" && shelvedBytes == Foundation.Data([6]), "A Swift implementation receives and returns a DataRef inside a map and keeps one after the call")
        let album = try timeline.albumOf(photo: try PolyGlueData.copy(Foundation.Data([3])))
        let albumBytes = try album["photo"]?.bytes()
        precondition(album.count == 1 && albumBytes == Foundation.Data([3]), "A Swift caller receives a DataRef inside a map")
        let bundled = try timeline.bundle(proof: Proof(photo: try PolyGlueData.copy(Foundation.Data([8])), caption: "dusk"), extra: try PolyGlueData.copy(Foundation.Data([9])))
        let bundledBytes = try bundled.map { try $0.bytes() }
        precondition(bundledBytes == [Foundation.Data([8]), Foundation.Data([9])], "A Swift caller passes and receives a DataRef inside a record, an optional and a list")
        let picked = try timeline.pick(photo: try PolyGlueData.copy(Foundation.Data([4])))
        let missing = try timeline.pick(photo: nil)

        guard case .success(let pickedPhoto) = picked, case .failure(let reason) = missing else {
            preconditionFailure("A Swift caller receives a DataRef inside a result")
        }

        let pickedBytes = try pickedPhoto.bytes()
        precondition(pickedBytes == Foundation.Data([4]) && reason == "missing", "A Swift caller receives a DataRef inside a result")
        precondition(framedPhoto == Foundation.Data([5, 6]) && mountedBytes == Foundation.Data([5, 6]), "A Swift implementation and closure keep a DataRef from a record after the call")
        let developed = try timeline.develop(retoucher: retoucher)
        let kept = try retoucher.developed.withLock { try $0?.bytes() }
        precondition(developed == "67" && kept == Foundation.Data([5, 6]), "An async Swift implementation keeps the DataRef it receives and returns a new one")
        let mounted = try timeline.mountWith(retoucher: retoucher)
        precondition(mounted == "dusk mounted:89", "An async Swift implementation receives DataRef values inside records and lists and returns one inside an optional record")

        let negative = Mutex<PolyGlueData?>(nil)
        let tinted = try timeline.tint { photo, shade in
            let offset = try shade.bytes()[0]
            photo = Foundation.Data(photo.map { $0 + offset })
            negative.withLock { $0 = shade }
            return try PolyGlueData.copy(Foundation.Data([4, 2]))
        }
        precondition(tinted == "101112:42", "A Swift closure writes a lent view and hands C++ a DataRef")
        let shade = try negative.withLock { try $0?.bytes() }
        precondition(shade == Foundation.Data([9]), "A Swift closure keeps a DataRef after its call")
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
