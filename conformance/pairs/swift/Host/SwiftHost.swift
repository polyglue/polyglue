import Foundation
import Pairs
import PolyGlue

/// Swift as one host of the process. The C++ host calls each action with the name of a host and reads whether it is done.
enum SwiftHost {
    // The actions run one after another on one thread, so no lock guards the clerk.
    nonisolated(unsafe) private static var met: (any Clerk)?

    static func run(_ action: String, _ other: String) throws -> Bool {
        switch action {
        case "join":
            try join(other)
        case "verify":
            try verify(other)
        case "attach":
            return try attach(other)
        case "detach":
            return try detach()
        case "meet":
            return try meet(other)
        case "miss":
            try miss(other)
        default:
            throw SwiftPairError("The Swift host has no action \(action)")
        }

        return true
    }

    private static func join(_ host: String) throws {
        try Roster.join(host: host, partner: SwiftPartner())
        try Roster.joinStamps(host: host, partner: SwiftStampPartner())
        try Roster.joinModels(host: host, partner: SwiftModelPartner())
        try Roster.joinObjects(host: host, partner: SwiftObjectPartner())
        try Roster.joinFlows(host: host, partner: SwiftFlowPartner())
        try Roster.joinBuffers(host: host, partner: SwiftBufferPartner())
        try Roster.joinSlots(host: host, partner: SwiftSlotPartner())
        try Roster.joinTravels(host: host, partner: SwiftTravelPartner())
    }

    private static func verify(_ provider: String) throws {
        let recorder = SwiftRecorder(provider: provider)
        try SwiftConsumer(partner: Roster.find(host: provider), recorder: recorder).verify()
        try SwiftStampConsumer(partner: Roster.findStamps(host: provider), recorder: recorder).verify()
        try SwiftModelConsumer(partner: Roster.findModels(host: provider), recorder: recorder).verify()
        try SwiftObjectConsumer(partner: Roster.findObjects(host: provider), recorder: recorder).verify()
        try waitFor { try await verifyAsync(recorder) }
    }

    private static func verifyAsync(_ recorder: SwiftRecorder) async throws {
        try SwiftSlotConsumer(partner: Roster.findSlots(host: recorder.provider), recorder: recorder).verify()
        try await SwiftFlowConsumer(partner: Roster.findFlows(host: recorder.provider), recorder: recorder).verify()
        try await SwiftBufferConsumer(partner: Roster.findBuffers(host: recorder.provider), recorder: recorder).verify()
        try await SwiftTravelConsumer(partner: Roster.findTravels(host: recorder.provider), recorder: recorder).verify()
    }

    private static func attach(_ host: String) throws -> Bool {
        try ServiceRegistry.set((any Clerk).self, SwiftClerk(number: 9))
        return try ServiceRegistry.get((any Clerk).self).name() == "\(host):9"
    }

    // Reports whether Swift left the process runtime. Another host can still hold a Swift object for a moment.
    private static func detach() throws -> Bool {
        let status = try SwiftRecorder.failure { try ServiceRegistry.close(timeoutMilliseconds: 100) }

        guard status == .ok || status == .drainPending else {
            throw PolyGlueRuntimeError(status)
        }

        return status == .ok
    }

    // Calls the clerk of a host before it detaches, and miss finds the slot empty after that.
    private static func meet(_ provider: String) throws -> Bool {
        let clerk = try ServiceRegistry.get((any Clerk).self)
        met = clerk
        return try clerk.name() == "\(provider):9"
    }

    private static func miss(_ provider: String) throws {
        guard let clerk = met else {
            throw SwiftPairError("Swift met no clerk")
        }

        met = nil
        try SwiftRecorder(provider: provider).require(try SwiftSlotConsumer.isEmpty(clerk), "services.slot.host-detach", "input-output")
    }

    // The thread of the hosts belongs to C++, so it can wait while the pool of Swift runs the work.
    private static func waitFor(_ work: @escaping @Sendable () async throws -> Void) throws {
        let ended = DispatchSemaphore(value: 0)
        let outcome = SwiftOutcome()
        Task {
            await outcome.record(work)
            ended.signal()
        }
        ended.wait()
        try outcome.get()
    }
}

/// Returns one when the action is done, zero when it is not, and minus one after a failure, which it prints.
@_cdecl("pairs_swift_run")
public func runSwiftHost(_ action: UnsafePointer<CChar>, _ other: UnsafePointer<CChar>) -> Int32 {
    do {
        return try SwiftHost.run(String(cString: action), String(cString: other)) ? 1 : 0
    } catch {
        FileHandle.standardError.write(Data("\(error)\n".utf8))
        return -1
    }
}
