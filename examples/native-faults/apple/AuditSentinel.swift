import VaultKit

// The object an audit closure captures, so a sweep can prove the bridge releases the closure it retained once the call ends.
final class AuditSentinel: Sendable {
    func line(_ entry: Entry) -> String {
        "audited \(entry.label) \(entry.tags.count)"
    }
}
