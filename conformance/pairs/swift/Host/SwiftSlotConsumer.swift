import Pairs
import PolyGlue

/// Reaches the clerk of a partner through its slot from Swift and records each passed case.
struct SwiftSlotConsumer {
    let partner: any SlotPartner
    let recorder: SwiftRecorder

    static func isEmpty(_ clerk: any Clerk) throws -> Bool {
        try !ServiceRegistry.contains((any Clerk).self) && SwiftRecorder.failure { _ = try clerk.name() } == .missingService
    }

    func verify() throws {
        try ServiceRegistry.clear((any Clerk).self)
        let clerk = try ServiceRegistry.get((any Clerk).self)
        try require(try Self.isEmpty(clerk), "missing-service")
        try partner.setClerk(number: 1)
        try require(try holds(clerk, 1), "set")
        try partner.setClerk(number: 2)
        try require(try holds(clerk, 2), "replace")
        try partner.clearClerk()
        try require(try Self.isEmpty(clerk), "clear")
    }

    private func holds(_ clerk: any Clerk, _ number: Int32) throws -> Bool {
        try ServiceRegistry.contains((any Clerk).self) && clerk.name() == "\(recorder.provider):\(number)"
    }

    private func require(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "services.slot.\(name)", "input-output")
    }
}
