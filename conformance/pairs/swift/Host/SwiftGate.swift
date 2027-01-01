/// Lets one waiting call go for every opening, which can also come first.
final class SwiftGate: Sendable {
    private let openings: AsyncStream<Void>
    private let opener: AsyncStream<Void>.Continuation

    init() {
        (openings, opener) = AsyncStream.makeStream()
    }

    func open() {
        opener.yield()
    }

    func wait() async {
        var iterator = openings.makeAsyncIterator()
        await iterator.next()
    }
}
