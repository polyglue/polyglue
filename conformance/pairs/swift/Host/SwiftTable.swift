/// The values of one type in their order. The value after a known one is the answer of a partner.
struct SwiftTable<Value: Sendable>: Sendable {
    let entries: [(id: String, value: Value)]
    let same: @Sendable (Value, Value) -> Bool

    init(_ entries: [(id: String, value: Value)], same: @escaping @Sendable (Value, Value) -> Bool) {
        self.entries = entries
        self.same = same
    }

    // The first match counts, because the minimum of an unsigned type is zero.
    func follow(_ value: Value) throws -> Value {
        guard let index = entries.firstIndex(where: { same($0.value, value) }) else {
            throw SwiftPairError("Swift received a value that is not a case")
        }

        return entries[(index + 1) % entries.count].value
    }
}

extension SwiftTable where Value: Equatable {
    init(_ entries: [(id: String, value: Value)]) {
        self.init(entries, same: { $0 == $1 })
    }
}
