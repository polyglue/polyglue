import CallbacksBindings
import Synchronization

// Keeps a retained C++ callback after the call that delivered it.
final class SwiftUploader: Uploader, Sendable {
    private let kept = Mutex<(@Sendable (Int64, Int64) throws -> Bool)?>(nil)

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

    func fire(done: Int64) throws -> Bool {
        guard let progress = kept.withLock({ $0 }) else {
            throw PolyGlueRuntimeError(.invalidState)
        }

        return try progress(done, done)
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
    static func expect(_ condition: Bool, _ message: String) {
        if !condition {
            fatalError(message)
        }
    }

    static func main() throws {
        let downloader = try Downloader.create()
        let calls = Mutex(0)
        let sent = try downloader.run(size: 5) { done, total in
            calls.withLock { $0 += 1 }
            return calls.withLock { $0 } < 3 && done <= total
        }
        expect(sent == 2 && calls.withLock { $0 } == 3, "C++ calls a scoped Swift closure during the call")

        try downloader.keep { done, _ in done == 7 }
        expect(try downloader.fire(done: 7), "C++ keeps a retained Swift closure after the call")
        try downloader.forget()

        expect(try downloader.once(label: { $0 + "!" }, text: "go") == "go!", "A one-shot Swift closure runs once")

        try downloader.escape { _, _ in true }
        expect(try downloader.late() == Int32(PolyGlueStatus.staleHandle.rawValue), "A scoped Swift closure kept by C++ is stale after its call")

        do {
            _ = try downloader.run(size: 3) { _, _ in throw PolyGlueRuntimeError(.cancelled) }
            expect(false, "A throwing closure fails the call")
        } catch let error as PolyGlueRuntimeError {
            expect(error.status == .cancelled, "A status a Swift closure throws reaches the caller")
        }

        let report = try Checker.verify(uploader: SwiftUploader())
        expect(report == "ok", "C++ drives a Swift uploader with lambdas: \(report)")
        print("Swift callbacks passed")
    }
}
