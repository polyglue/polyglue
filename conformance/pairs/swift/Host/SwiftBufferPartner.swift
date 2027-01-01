import Foundation
import Pairs
import PolyGlue
import Synchronization

/// The partner that Swift implements for views and shared bytes.
final class SwiftBufferPartner: BufferPartner {
    private let gate = SwiftGate()
    private let stored = Mutex<PolyGlueData?>(nil)

    func checksum(data: Data) -> UInt32 {
        SwiftBytes.sum(data)
    }

    // A view arrives as Data of Swift, so nothing that Swift keeps reads the memory of the caller.
    func readsOldView() -> Bool {
        false
    }

    func advance(data: inout Data) {
        for index in data.indices {
            data[index] &+= 1
        }
    }

    func keep(data: PolyGlueData) {
        stored.withLock { $0 = data }
    }

    func keepSlice(data: PolyGlueData, offset: Int32, length: Int32) throws {
        keep(data: try data.slice(offset: Int(offset), count: Int(length)))
    }

    func kept() throws -> PolyGlueData {
        guard let data = stored.withLock({ $0 }) else {
            throw SwiftPairError("The Swift partner keeps no bytes")
        }

        return data
    }

    func drop() {
        stored.withLock { $0 = nil }
    }

    func create(first: Int32, size: Int32) throws -> PolyGlueData {
        let data = try SwiftBytes.create(first, size)
        keep(data: data)
        return data
    }

    func sumWhenOpen(data: PolyGlueData) async throws -> UInt32 {
        await gate.wait()
        return SwiftBytes.sum(try data.bytes())
    }

    func open() {
        gate.open()
    }
}
