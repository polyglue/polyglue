import Pairs

/// The partner that Swift implements for the service slot of Clerk.
final class SwiftSlotPartner: SlotPartner, Sendable {
    func setClerk(number: Int32) throws {
        try ServiceRegistry.set((any Clerk).self, SwiftClerk(number: number))
    }

    func clearClerk() throws {
        try ServiceRegistry.clear((any Clerk).self)
    }

    func notifyClerk() throws {
        try ServiceRegistry.notify((any Clerk).self)
    }
}
