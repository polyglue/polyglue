import Pairs
import PolyGlue

/// Compares the answers of one partner and records each passed case.
struct SwiftRecorder: Sendable {
    let provider: String

    func run<Value>(_ table: SwiftTable<Value>, next: (Value) throws -> Value, echo: (Value) throws -> Value) throws {
        for (id, value) in table.entries {
            try require(table.same(try next(value), try table.follow(value)), id, "input-output")
            try require(table.same(try echo(value), value), id, "round-trip")
        }
    }

    func require(_ condition: Bool, _ id: String, _ usage: String) throws {
        guard condition else {
            throw SwiftPairError("\(id) \(usage) swift->\(provider) returned another value")
        }

        // A value without a name is only checked, because its case has one more value after it.
        if !id.isEmpty {
            try Roster.passed(caseId: id, usage: usage, consumer: "swift", provider: provider)
        }
    }

    static func failure(_ operation: () throws -> Void) throws -> PolyGlueStatus {
        do {
            try operation()
        } catch let error as PolyGlueRuntimeError {
            return error.status
        }

        return .ok
    }

    static func failure(_ operation: () async throws -> Void) async throws -> PolyGlueStatus {
        do {
            try await operation()
        } catch let error as PolyGlueRuntimeError {
            return error.status
        }

        return .ok
    }

    /// Waits up to ten seconds until the condition holds.
    static func becomes(_ condition: () throws -> Bool) async throws -> Bool {
        for _ in 0..<10_000 {
            if try condition() {
                return true
            }

            try await Task.sleep(for: .milliseconds(1))
        }

        return false
    }
}
