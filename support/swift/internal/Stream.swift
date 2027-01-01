import polyglue

extension Bridge {
    /// A stream, which one reader reads once.
    package enum Stream<Element: Codec>: Codec where Element.Value: Sendable {
        package static func read(_ native: polyglue_token) throws -> AsyncThrowingStream<Element.Value, any Error> {
            let reader = try StreamReader<Element>(native)
            return AsyncThrowingStream { try await reader.next() }
        }

        package static func write(_ value: AsyncThrowingStream<Element.Value, any Error>, _ memory: Memory) throws -> polyglue_token {
            let source = try StreamWriter<Element>.start(value)
            memory.whenRefused { _ = polyglue_stream_release(source, nil) }
            return source
        }
    }
}
