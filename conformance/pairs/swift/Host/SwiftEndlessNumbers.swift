import Synchronization

/// The numbers from zero until the reader cancels. It counts a number as handed over when the reader asks for the one after it.
final class SwiftEndlessNumbers: AsyncSequence, Sendable {
    /// Its reader lets it go at the end of the stream, which ends the stream for the partner too.
    final class Iterator: AsyncIteratorProtocol {
        private let numbers: SwiftEndlessNumbers
        private var started = false

        init(_ numbers: SwiftEndlessNumbers) {
            self.numbers = numbers
        }

        deinit {
            numbers.streaming.store(false, ordering: .sequentiallyConsistent)
        }

        func next() async -> Int32? {
            await Task.yield()

            guard started else {
                started = true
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

    func makeAsyncIterator() -> Iterator {
        Iterator(self)
    }
}
