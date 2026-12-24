import Callbacks
import Synchronization

// Keeps a retained C++ callback after the call that delivered it.
final class SwiftUploader: Uploader, Sendable {
    // Locks the weak receipt for this call only, so Swift never keeps it alive.
    func weigh(receipt: PolyGlueWeakRef<Receipt>) throws -> Int64 {
        try receipt.lock()?.total() ?? -1
    }

    func rewatch(watch: Watch) throws -> Watch {
        watch
    }

    func line(receipts: [PolyGlueWeakRef<Receipt>]) throws -> [PolyGlueWeakRef<Receipt>] {
        receipts.reversed()
    }

    func rooms(rooms: [PolyGlueTextKey: PolyGlueWeakRef<Receipt>]) throws -> [PolyGlueTextKey: PolyGlueWeakRef<Receipt>] {
        rooms.filter { "aeiou".contains($0.key.text.prefix(1)) }
    }

    func first(receipts: [PolyGlueWeakRef<Receipt>]) throws -> PolyGlueResult<PolyGlueWeakRef<Receipt>, String> {
        receipts.first.map { .success($0) } ?? .failure("nobody")
    }

    func regroup(crowd: Crowd) throws -> Crowd {
        Crowd(members: crowd.members.reversed(), rooms: crowd.rooms, lead: crowd.lead)
    }

    func members(crowd: Crowd) throws -> PolyGlueStream<PolyGlueWeakRef<Receipt>> {
        PolyGlueStream(AsyncStream { continuation in
            for member in crowd.members {
                continuation.yield(member)
            }

            continuation.finish()
        })
    }

    func crowds(crowd: Crowd) throws -> PolyGlueStream<Crowd> {
        PolyGlueStream(AsyncStream { continuation in
            continuation.yield(Crowd(members: crowd.members.reversed(), rooms: crowd.rooms, lead: crowd.lead))
            continuation.finish()
        })
    }

    func regroupLater(lead: PolyGlueWeakRef<Receipt>, crowd: Crowd) async throws -> Crowd {
        await Task.yield()
        return Crowd(members: crowd.members.reversed(), rooms: crowd.rooms, lead: .success(lead))
    }

    private let kept = Mutex<(@Sendable (Int64, Int64) throws -> Bool)?>(nil)
    // The parcel the last wrap call kept, whose C++ label works after that call.
    private let wrapped = Mutex<Parcel?>(nil)

    func send(size: Int64, progress: (Int64, Int64) throws -> Bool) throws -> Int64 {
        var done: Int64 = 0

        while try done < size && progress(done + 1, size) {
            done += 1
        }

        return done
    }

    func keep(progress: @escaping @Sendable (Int64, Int64) throws -> Bool) throws {
        kept.withLock { $0 = progress }
    }

    // Hands the C++ survey a Swift progress closure that accepts odd steps.
    func survey(size: Int64, survey: (Int64, (Int64, Int64) throws -> Bool) throws -> Int64) throws -> Int64 {
        try survey(size) { done, _ in done % 2 == 1 }
    }

    // Asks the C++ brand for a label and names one text with it.
    func brand(brand: (String) throws -> (String) throws -> String) throws -> String {
        try brand("<")("x")
    }

    // Returns a parcel of Swift labels that C++ owns after this call.
    func parcel(prefix: String) throws -> Parcel {
        Parcel(name: "swift", label: { value in prefix + value }, spare: { value in value + "?" })
    }

    // Keeps the parcel, so its C++ label works after this call.
    func wrap(parcel: Parcel) throws -> String {
        wrapped.withLock { $0 = parcel }
        return try parcel.label("w")
    }

    func rewrap(text: String) throws -> String {
        guard let parcel = wrapped.withLock({ $0 }) else {
            return ""
        }

        return try parcel.label(text)
    }

    func labels(prefixes: [String]) throws -> [@Sendable (String) throws -> String] {
        prefixes.map { prefix in { value in prefix + value } }
    }

    func attempt(prefix: String) throws -> Result<@Sendable (String) throws -> String, Refusal> {
        prefix.isEmpty ? .failure(.closed) : .success({ value in prefix + value })
    }

    // Returns a tag of a Swift label that C++ owns after this call.
    func tagOf(prefix: String) throws -> Tag {
        .named({ value in prefix + value })
    }

    func tag(tag: Tag) throws -> String {
        guard case .named(let label) = tag else {
            return ""
        }

        return try label("t")
    }

    func boards(prefixes: [String]) throws -> [PolyGlueTextKey: @Sendable (String) throws -> String] {
        Dictionary(uniqueKeysWithValues: prefixes.map { prefix in (PolyGlueTextKey(prefix), { @Sendable value in prefix + value }) })
    }

    func board(labels: [PolyGlueTextKey: @Sendable (String) throws -> String]) throws -> String {
        try labels.keys.sorted().map { key in try labels[key]?("k") ?? "" }.joined()
    }

    // Keeps the optional C++ callback, or forgets the kept one without it.
    func follow(progress: (@Sendable (Int64, Int64) throws -> Bool)?) throws {
        kept.withLock { $0 = progress }
    }

    func fire(done: Int64) throws -> Bool {
        guard let progress = kept.withLock({ $0 }) else {
            throw PolyGlueRuntimeError(.invalidState)
        }

        return try progress(done, done)
    }

    // Reports each step to the C++ callback from a task. The callback stays valid until this operation completes.
    func push(steps: Int64, progress: @escaping @Sendable (Int64, Int64) throws -> Bool) async throws -> Int64 {
        var done: Int64 = 0

        while try done < steps && progress(done + 1, steps) {
            await Task.yield()
            done += 1
        }

        return done
    }

    // Completes with a Swift progress closure that C++ owns.
    func pacing(step: Int64) async throws -> @Sendable (Int64, Int64) throws -> Bool {
        await Task.yield()
        return { done, total in done + step <= total }
    }

    // The one-shot C++ label works once until this operation completes, so the second call fails with invalidState.
    func nameLater(label: @escaping @Sendable (String) throws -> String, text: String) async throws -> String {
        await Task.yield()
        let first = try label(text)

        do {
            _ = try label(text)
            return "invoked twice"
        } catch let error as PolyGlueRuntimeError {
            return error.status == .invalidState ? first : "unexpected status"
        }
    }

    func probe(steps: Int64, progress: (@Sendable (Int64, Int64) throws -> Bool)?) async throws -> Int64 {
        await Task.yield()

        guard let progress else {
            return -1
        }

        return try Int64((1...steps).filter { try progress($0, steps) }.count)
    }

    func lineup(prefixes: [String]) async throws -> [@Sendable (String) throws -> String] {
        await Task.yield()
        return try labels(prefixes: prefixes)
    }

    // Returns a label closure that C++ owns after this call.
    func tagger(prefix: String) throws -> (String) throws -> String {
        { value in prefix + value }
    }

    // Names the text with the optional C++ closure, or keeps it without one.
    func relabel(text: String, label: ((String) throws -> String)?) throws -> String {
        guard let label else {
            return text
        }

        return try label(text)
    }

    // Asks the C++ closure for a receipt and reads its total.
    func settle(total: Int64, issue: (Int64) throws -> Receipt) throws -> Int64 {
        try issue(total).total()
    }

    // A one-shot label admits one call, so the second call fails with invalidState.
    func name(label: (String) throws -> String, text: String) throws -> String {
        let first = try label(text)

        do {
            _ = try label(text)
            return "invoked twice"
        } catch let error as PolyGlueRuntimeError {
            return error.status == .invalidState ? first : "unexpected status"
        }
    }
}

@main
struct CallbacksCheck {
    // Issues a receipt and hands C++ weak references to it. The receipt lives only in this function, so every weak reference is empty after it returns.
    static func lend(_ downloader: Downloader, _ uploader: SwiftUploader) async throws -> (PolyGlueWeakRef<Receipt>, [Watch], [PolyGlueWeakRef<Receipt>]) {
        let receipt = try downloader.issue(total: 7)
        let weak = try PolyGlueWeakRef(receipt)
        try downloader.remember(receipt: weak)
        let watch = try downloader.watch(watch: Watch(name: "door", target: weak, backup: weak))
        let rewatched = try Checker.rewatch(uploader: uploader, watch: Watch(name: "gate", target: weak, backup: nil))
        expect(try downloader.recall() == 7 && weak.lock()?.total() == 7, "C++ locks a weak reference Swift passed while the receipt lives")
        expect(try watch.name == "door!" && watch.target.lock()?.total() == 7 && watch.backup?.lock()?.total() == 7, "A record carries weak references to C++ and back")
        expect(try Checker.weigh(uploader: uploader, receipt: weak) == 7 && rewatched.name == "gate" && rewatched.target.lock()?.total() == 7 && rewatched.backup == nil, "A Swift implementation receives and returns weak references C++ passes")
        let other = try downloader.issue(total: 9)
        let backup = try PolyGlueWeakRef(other)
        let roster = try Checker.roster(uploader: uploader, receipts: [weak, backup], named: ["attic": weak, "barn": backup, "oak": backup])
        expect(try roster.map { try $0.lock()?.total() ?? -1 } == [7, 9, 7, 7, 9], "Lists, maps and results of weak references cross both ways")
        let occupant = try downloader.occupant(named: ["attic": weak], name: "attic")
        let found: PolyGlueWeakRef<Receipt>? = if case .success(let value) = occupant { value } else { nil }
        expect(try found?.lock()?.total() == 7, "A result holds a weak reference")
        let missing = try downloader.occupant(named: ["attic": weak], name: "cellar")
        let empty: String? = if case .failure(let error) = missing { error } else { nil }
        expect(empty == "cellar is empty", "A result fails without a weak reference")
        let crowd = Crowd(members: [weak, backup], rooms: ["attic": weak], lead: .success(backup))
        let crowds = [try downloader.regroup(crowd: crowd), try Checker.relayCrowd(uploader: uploader, crowd: crowd)]
        for regrouped in crowds {
            let lead: PolyGlueWeakRef<Receipt>? = if case .success(let value) = regrouped.lead { value } else { nil }
            expect(try regrouped.members.map { try $0.lock()?.total() ?? -1 } == [9, 7] && regrouped.rooms["attic"]?.lock()?.total() == 7 && lead?.lock()?.total() == 9, "A record holds weak references in a list, a map and a result")
        }
        let counter = try Counter.create()
        let noticed = try await counter.noticeLater(receipt: weak)
        let later = [try await counter.regroupLater(lead: weak, crowd: crowd), try await counter.relayLater(uploader: uploader, lead: weak, crowd: crowd)]
        expect(try noticed.lock()?.total() == 7, "A weak reference crosses an async operation directly")
        for regrouped in later {
            let lead: PolyGlueWeakRef<Receipt>? = if case .success(let value) = regrouped.lead { value } else { nil }
            expect(try regrouped.members.map { try $0.lock()?.total() ?? -1 } == [9, 7] && regrouped.rooms["attic"]?.lock()?.total() == 7 && lead?.lock()?.total() == 7, "Weak references cross async operations both ways")
        }
        // Weak references cross streams directly and inside records, from C++ and from the streams of the Swift uploader through C++.
        var streamed: [PolyGlueWeakRef<Receipt>] = []
        for try await member in try counter.members(crowd: crowd) {
            streamed.append(member)
        }
        for try await member in try counter.relayMembers(uploader: uploader, crowd: crowd) {
            streamed.append(member)
        }
        var streamedCrowds: [Crowd] = []
        for try await item in try counter.crowds(crowd: crowd) {
            streamedCrowds.append(item)
        }
        for try await item in try counter.relayCrowds(uploader: uploader, crowd: crowd) {
            streamedCrowds.append(item)
        }
        expect(try streamed.map { try $0.lock()?.total() ?? -1 } == [7, 9, 7, 9] && streamedCrowds.map { try $0.members.map { try $0.lock()?.total() ?? -1 } } == [[7, 9], [7, 9], [9, 7]], "Weak references cross streams both ways")
        return (weak, [watch, rewatched], [try downloader.remembered(), noticed] + (found.map { [$0] } ?? []) + roster + streamed + (crowds + later + streamedCrowds).flatMap { $0.members + Array($0.rooms.values) })
    }

    static func weakReferences(_ downloader: Downloader) async throws {
        let uploader = SwiftUploader()
        let (weak, watches, remembered) = try await lend(downloader, uploader)
        expect(try downloader.recall() == -1 && Checker.weigh(uploader: uploader, receipt: weak) == -1, "C++ and Swift never keep a receipt alive through a weak reference")
        expect(try weak.lock() == nil && remembered.allSatisfy { try $0.lock() == nil } && watches.allSatisfy { try $0.target.lock() == nil && $0.backup?.lock() == nil }, "Swift weak references never keep a receipt alive")
    }

    static func expect(_ condition: Bool, _ message: String) {
        if !condition {
            fatalError(message)
        }
    }

    static func main() async throws {
        try await closedCallers()
        let downloader = try Downloader.create()
        let calls = Mutex(0)
        let sent = try downloader.run(size: 5) { done, total in
            calls.withLock { $0 += 1 }
            return calls.withLock { $0 } < 3 && done <= total
        }
        expect(sent == 2 && calls.withLock { $0 } == 3, "C++ calls a scoped Swift closure during the call")

        let nested = try downloader.run(size: 3) { _, _ in
            try downloader.run(size: 2) { _, _ in true } == 2
        }
        expect(nested == 3, "A Swift closure calls C++ again with a closure of its own")

        try downloader.keep { done, _ in done == 7 }
        expect(try downloader.fire(done: 7), "C++ keeps a retained Swift closure after the call")
        try downloader.forget()

        expect(try downloader.once(label: { $0 + "!" }, text: "go") == "go!", "A one-shot Swift closure runs once")

        var audited: Receipt?
        expect(try downloader.audit(total: 5) { receipt in
            audited = receipt
            return try receipt.total() == 5
        }, "A Swift closure receives a C++ receipt")
        guard let audited else {
            fatalError("A Swift closure keeps the C++ receipt it received")
        }
        expect(try audited.total() == 5, "A Swift closure keeps the C++ receipt it received after the call")
        expect(try downloader.settle(total: 9) { _ in audited } == 5, "C++ reads the receipt a Swift closure returns")
        expect(try downloader.maybe(count: 3, progress: nil) == -1, "Swift passes no optional progress closure")
        expect(try downloader.maybe(count: 3) { done, _ in done != 2 } == 2, "Swift passes a present optional progress closure")
        let surveyed = try downloader.survey(size: 4) { size, progress in
            var accepted: Int64 = 0

            for done in 1...size where try progress(done, size) {
                accepted += 1
            }

            return accepted
        }
        expect(surveyed == 3, "A Swift closure receives a C++ progress callback and calls it")
        expect(try downloader.brand { prefix in { value in prefix + value } } == "#a#b", "C++ calls the label a Swift closure returns")
        expect(try downloader.wrap(parcel: Parcel(name: "swift", label: { value in value + "!" })) == "a!" && downloader.rewrap(text: "z") == "z!", "C++ keeps a Swift label inside a parcel after the call")
        let parcel = try downloader.parcel(prefix: "#")
        expect(try parcel.label("x") == "#x" && parcel.spare?("y") == "y?", "Swift calls the C++ labels inside a returned parcel")
        expect(try downloader.tally(labels: [{ value in "1" + value }, { value in "2" + value }]) == "1x2x", "C++ calls a list of Swift labels")
        let labels = try downloader.labels(prefixes: ["a", "b"])
        expect(try labels.count == 2 && labels[0]("x") == "ax" && labels[1]("x") == "bx", "Swift calls a returned list of C++ labels")
        let attempted = try downloader.attempt(prefix: "t")
        expect(try attempted.get()("x") == "tx", "Swift calls a C++ label inside a result")
        if case .success = try downloader.attempt(prefix: "") {
            fatalError("C++ refuses a label for an empty prefix")
        }
        expect(try downloader.tag(tag: .plain("p")) == "p" && downloader.tag(tag: .spare(nil)) == "-" && downloader.tag(tag: .many([{ value in "1" + value }, { value in "2" + value }])) == "1x2x", "C++ reads Swift labels in variant cases")
        expect(try downloader.tag(tag: .named({ value in value + "!" })) == "a!" && downloader.retag(text: "z") == "z!", "C++ keeps a Swift label inside a variant after the call")
        guard case .named(let tagOf) = try downloader.tagOf(prefix: "#") else {
            fatalError("C++ returns a named tag")
        }
        expect(try tagOf("x") == "#x", "Swift calls the C++ label inside a returned variant")
        expect(try downloader.board(labels: ["b": { value in value + "2" }, "a": { value in value + "1" }]) == "a1b2", "C++ calls a map of Swift labels")
        let boards = try downloader.boards(prefixes: ["m", "n"])
        expect(try boards.count == 2 && boards["m"]?("x") == "mx" && boards["n"]?("x") == "nx", "Swift calls a returned map of C++ labels")
        let pace = try downloader.pacer(step: 2)
        expect(try pace(1, 3), "Swift calls the progress closure C++ returns after the call")
        expect(try !pace(2, 3), "The returned progress closure stops when the step does not fit")

        try downloader.escape { _, _ in true }
        expect(try downloader.late() == Int32(PolyGlueStatus.staleHandle.rawValue), "A scoped Swift closure kept by C++ is stale after its call")

        do {
            _ = try downloader.run(size: 3) { _, _ in throw PolyGlueRuntimeError(.cancelled) }
            expect(false, "A throwing closure fails the call")
        } catch let error as PolyGlueRuntimeError {
            expect(error.status == .cancelled, "A status a Swift closure throws reaches the caller")
        }

        let steps = Mutex<[Int64]>([])
        let counted = try await Counter.create().count(steps: 4) { done, _ in
            steps.withLock { $0.append(done) }
            return done < 3
        }
        expect(counted == 2 && steps.withLock { $0 } == [1, 2, 3], "C++ calls a Swift closure from a worker thread until an async count completes")

        let counter = try Counter.create()
        let pacing = try await counter.pacing(step: 2)
        let paced = try pacing(1, 3) && !pacing(2, 3)
        expect(paced, "Swift owns the progress callback an async C++ operation completes with")
        expect(try await counter.name(label: { "<\($0)>" }, text: "note") == "<note>", "C++ calls a one-shot Swift closure once from a worker thread")
        let absent = try await counter.probe(steps: 3, progress: nil)
        let present = try await counter.probe(steps: 3) { done, _ in done != 2 }
        expect(absent == -1 && present == 1, "An async C++ operation calls an optional Swift closure from a worker thread")
        let stacked = try await counter.stack(parcel: Parcel(name: "swift", label: { $0 + "!" }, spare: nil))
        expect(try stacked == "a!" && counter.restack(text: "z") == "z!", "C++ keeps a Swift closure inside a parcel an async operation passed")

        try await weakReferences(downloader)

        let report = try Checker.verify(uploader: SwiftUploader())
        expect(report == "ok", "C++ drives a Swift uploader with lambdas: \(report)")
        print("Swift callbacks passed")
    }

    // Closing Swift ends every reference Swift still holds, so none of them reaches C++ again, and a later use attaches Swift again.
    private static func closedCallers() async throws {
        let downloader = try Downloader.create()
        let counter = try Counter.create()
        let service = try ServiceRegistry.get(Downloader.self)
        let pacer = try downloader.pacer(step: 2)
        let receipt = try downloader.issue(total: 9)
        let weak = try PolyGlueWeakRef(receipt)
        let crowd = Crowd(members: [weak, weak], rooms: [:], lead: .success(weak))
        let unread = try counter.members(crowd: crowd)
        var reading = try counter.members(crowd: crowd).makeAsyncIterator()
        let first = try await reading.next()
        expect(first != nil && attached(try receipt.total()) == 9 && attached(try pacer(1, 3)) == true && attached(try weak.lock()) != nil, "Every reference works while Swift is attached")
        await refused(.missingService, "An empty service answers") { try service.fire(done: 1) }

        try ServiceRegistry.close(timeoutMilliseconds: 5_000)
        await refused(.closedAttachment, "A proxy reaches no C++ object") { try receipt.total() }
        await refused(.closedAttachment, "A service resolves no implementation") { try service.fire(done: 1) }
        await refused(.closedAttachment, "A callback reaches no C++ closure") { try pacer(1, 3) }
        await refused(.closedAttachment, "A weak reference locks nothing") { try weak.lock() }
        await refused(.closedAttachment, "A proxy gives no weak reference") { try PolyGlueWeakRef(receipt) }
        await refused(.closedAttachment, "An async call never starts") { try await counter.pacing(step: 2) }

        do {
            for try await _ in unread {
                expect(false, "An unread stream has no reader after Swift closed")
            }

            expect(false, "An unread stream fails after Swift closed")
        } catch let error as PolyGlueRuntimeError {
            expect(error.status == .closedAttachment, "An unread stream has no reader after Swift closed: \(error.status)")
        }

        do {
            _ = try await reading.next()
            expect(false, "An open stream asks for no item after Swift closed")
        } catch let error as PolyGlueRuntimeError {
            expect(error.status == .closedAttachment, "An open stream asks for no item after Swift closed: \(error.status)")
        }

        let later = try Downloader.create().issue(total: 4).total()
        expect(later == 4, "A later use attaches Swift again")
        await refused(.closedAttachment, "A later use never revives an earlier reference") { try receipt.total() }
    }

    private static func attached<Value>(_ value: @autoclosure () throws -> Value) -> Value? {
        try? value()
    }

    private static func refused(_ expected: PolyGlueStatus, _ what: String, _ action: () async throws -> Any?) async {
        do {
            _ = try await action()
            expect(false, "\(what): the call passed")
        } catch let error as PolyGlueRuntimeError {
            expect(error.status == expected, "\(what): \(error.status)")
        } catch {
            expect(false, "\(what): \(error)")
        }
    }
}
