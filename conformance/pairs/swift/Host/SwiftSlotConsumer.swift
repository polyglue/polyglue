import Pairs

/// Reaches the clerk of a partner through its slot from Swift and records each passed case.
struct SwiftSlotConsumer {
    let partner: any SlotPartner
    let recorder: SwiftRecorder

    static func isEmpty(_ clerk: any Clerk) throws -> Bool {
        try !ServiceRegistry.contains((any Clerk).self) && SwiftRecorder.failure { _ = try clerk.name() } == .missingService
    }

    // The first signal comes when the observation starts, and each later one after a change.
    func verify() async throws {
        try ServiceRegistry.clear((any Clerk).self)
        let clerk = try ServiceRegistry.get((any Clerk).self)
        try require(try Self.isEmpty(clerk), "missing-service")
        let signals = SwiftCounter(label: "signals", start: 0)
        let changes = try ServiceRegistry.observe((any Clerk).self)
        let watching = Task {
            for await _ in changes {
                _ = signals.add(amount: 1)
            }
        }
        let watched = try await SwiftRecorder.becomes { signals.total > 0 }
        try partner.setClerk(number: 1)
        let set = try await SwiftRecorder.becomes { signals.total > 1 }
        try require(try holds(clerk, 1), "set")
        try partner.notifyClerk()
        let notified = try await SwiftRecorder.becomes { signals.total > 2 }
        try partner.setClerk(number: 2)
        try require(try holds(clerk, 2), "replace")
        watching.cancel()
        await watching.value
        let count = signals.total
        try partner.clearClerk()
        try require(watched && set && notified && signals.total == count, "observe")
        try require(try Self.isEmpty(clerk), "clear")
    }

    private func holds(_ clerk: any Clerk, _ number: Int32) throws -> Bool {
        try ServiceRegistry.contains((any Clerk).self) && clerk.name() == "\(recorder.provider):\(number)"
    }

    private func require(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "services.slot.\(name)", "input-output")
    }
}
