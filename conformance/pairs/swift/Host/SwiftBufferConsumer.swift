import Foundation
import Pairs
import PolyGlue

/// Lends and shares bytes with a partner from Swift and records each passed case.
struct SwiftBufferConsumer {
    let partner: any BufferPartner
    let recorder: SwiftRecorder

    func verify() async throws {
        try verifyViews()
        try await verifyRetention()
        try verifyCopies()
        try verifyRelease()
    }

    // Swift lends the memory of its own Data, and the compiler gives the partner the only access to an inout value. A copy made before the call keeps its bytes.
    private func verifyViews() throws {
        var data = SwiftBytes.range(3, 100)
        try requireBorrowed(try partner.checksum(data: data) == 5250, "data-view.scoped-view")
        try requireBorrowed(try !partner.readsOldView(), "data-view.rejected-escape")
        let copy = data
        try partner.advance(data: &data)
        let advanced = data == SwiftBytes.range(4, 100) && copy == SwiftBytes.range(3, 100)
        try partner.advance(data: &data)
        try requireBorrowed(advanced && data == SwiftBytes.range(5, 100), "mutable-data-view.mutation-exclusivity")
    }

    // The call takes its own reference, so the caller releases the bytes while it runs.
    private func verifyRetention() async throws {
        async let sum = partner.sumWhenOpen(data: try SwiftBytes.create(3, 100))
        try partner.open()
        try requireOwned(try await sum == 5250, "async-retention")
        try partner.keepSlice(data: try SwiftBytes.create(3, 100), offset: 10, length: 20)
        try requireOwned(try SwiftBytes.are(try partner.kept(), 13, 20), "retained-slice")
        try partner.drop()
    }

    private func verifyCopies() throws {
        let data = try SwiftBytes.create(3, 100)
        let before = PolyGlueData.copyCount().copies
        try partner.keep(data: data)
        let returned = try partner.kept()
        let shared = PolyGlueData.copyCount().copies
        let copy = try PolyGlueData.copy(SwiftBytes.range(7, 3))
        let after = PolyGlueData.copyCount().copies
        try requireOwned(try shared == before && after == before + 1 && SwiftBytes.are(returned, 3, 100) && SwiftBytes.are(copy, 7, 3), "copy-count")
        try partner.drop()
    }

    private func verifyRelease() throws {
        let created = try partner.create(first: 40, size: 16)
        let data = try SwiftBytes.create(3, 100)
        try partner.keep(data: data)
        let shared = try SwiftRecorder.failure { try SwiftBytes.write(SwiftBytes.range(60, 100), to: data) }
        try partner.drop()
        try SwiftBytes.write(SwiftBytes.range(60, 100), to: data)
        try requireOwned(try SwiftBytes.are(created, 40, 16) && shared == .invalidState && SwiftBytes.are(data, 60, 100), "owner-release")
        let before = try Roster.freedCount()
        try partner.keep(data: try Roster.trackedData())
        let held = try Roster.freedCount() == before
        try partner.drop()
        try requireOwned(try held && Roster.freedCount() == before + 1, "teardown")
    }

    private func requireBorrowed(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "buffers.\(name)", "borrowed-data")
    }

    private func requireOwned(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "buffers.data-ref.\(name)", "owned-data")
    }
}
