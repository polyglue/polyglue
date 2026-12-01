/// Reads a stream one item at a time, so a native producer never runs ahead of the consumer by more than one item.
public struct PolyGlueStreamIterator<Element: Swift.Sendable>: Swift.AsyncIteratorProtocol {
    private let step: () async throws -> Element?

    package init(step: @escaping () async throws -> Element?) {
        self.step = step
    }

    public mutating func next() async throws -> Element? {
        try await step()
    }
}
