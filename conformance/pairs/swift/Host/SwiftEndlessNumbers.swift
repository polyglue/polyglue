import Synchronization

/// The numbers from zero until the reader cancels. It counts a number as handed over when the reader asks for the one after it.
final class SwiftEndlessNumbers: Sendable {
    /// Its reader lets it go at the end of the stream, which ends the stream for the partner too.
    final class Iterator: Sendable {
        private let numbers: SwiftEndlessNumbers
        private let started = Atomic(false)

        init(_ numbers: SwiftEndlessNumbers) {
            self.numbers = numbers
        }

        deinit {
            numbers.streaming.store(false, ordering: .sequentiallyConsistent)
        }

        func next() async -> Int32? {
            await Task.yield()

            guard started.exchange(true, ordering: .sequentiallyConsistent) else {
                return 0
            }

            return numbers.count.add(1, ordering: .sequentiallyConsistent).newValue
        }
    }

    private let count = Atomic<Int32>(0)
    private let streaming = Atomic(true)

    var isStreaming: Bool {
        streaming.load(ordering: .sequentiallyConsistent)
    }

    var producedCount: Int32 {
        count.load(ordering: .sequentiallyConsistent)
    }

    func stream() -> AsyncThrowingStream<Int32, any Error> {
        let iterator = Iterator(self)
        return AsyncThrowingStream { await iterator.next() }
    }
}
