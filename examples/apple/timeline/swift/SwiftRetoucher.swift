import Foundation
import Synchronization
import Timeline

// A Swift retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins, frames or develops and prints new shared photos.
final class SwiftRetoucher: Retoucher, Sendable {
    let pinned = Mutex<PolyGlueData?>(nil)
    let developed = Mutex<PolyGlueData?>(nil)
    let framed = Mutex<PolyGlueData?>(nil)

    func measure(photo: Foundation.Data) throws -> Swift.UInt32 {
        photo.reduce(0) { $0 + Swift.UInt32($1) }
    }

    func brighten(photo: inout Foundation.Data) throws {
        photo = Foundation.Data(photo.map { $0 + 10 })
    }

    func pin(photo: PolyGlueData) throws {
        pinned.withLock { $0 = photo }
    }

    func print(size: Swift.Int32) throws -> PolyGlueData {
        try PolyGlueData.copy(Foundation.Data((0..<Swift.UInt8(size)).map { 7 + $0 }))
    }

    // Keeps the shared photo of the proof C++ passed and answers with a new proof one brighter.
    func frame(proof: Proof) throws -> Proof {
        framed.withLock { $0 = proof.photo }
        return Proof(photo: try PolyGlueData.copy(Foundation.Data(try proof.photo.bytes().map { $0 + 1 })), caption: proof.caption + " framed")
    }

    // Keeps the shared photo C++ passed after the operation ends, and answers with a new photo one brighter.
    func develop(photo: PolyGlueData) async throws -> PolyGlueData {
        developed.withLock { $0 = photo }
        return try PolyGlueData.copy(Foundation.Data(try photo.bytes().map { $0 + 1 }))
    }
}
