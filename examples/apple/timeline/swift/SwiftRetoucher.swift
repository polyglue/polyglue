import Foundation
import Synchronization
import Timeline

// A Swift retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins, frames or develops and prints new shared photos.
final class SwiftRetoucher: Retoucher, Sendable {
    let pinned = Mutex<PolyGlueData?>(nil)
    let developed = Mutex<PolyGlueData?>(nil)
    let framed = Mutex<PolyGlueData?>(nil)
    let kept = Mutex<[PolyGlueData]>([])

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

    // Keeps the shared photos C++ passed and answers with the extra photo first and the others reversed.
    func gather(photos: [PolyGlueData], extra: PolyGlueData?) throws -> [PolyGlueData] {
        kept.withLock { $0.append(contentsOf: photos) }
        return (extra.map { [$0] } ?? []) + photos.reversed()
    }

    // Keeps the shared photo C++ passed and answers with a new photo twice as bright.
    func choose(photo: PolyGlueData) throws -> PolyGlueResult<PolyGlueData, Swift.String> {
        kept.withLock { $0.append(photo) }
        return .success(try PolyGlueData.copy(Foundation.Data(try photo.bytes().map { $0 * 2 })))
    }

    // Keeps the dusk photo C++ passed and answers with the dawn photo and a new noon photo.
    func shelve(album: [PolyGlueTextKey: PolyGlueData]) throws -> [PolyGlueTextKey: PolyGlueData] {
        kept.withLock { $0.append(contentsOf: album["dusk"].map { [$0] } ?? []) }
        var shelved: [PolyGlueTextKey: PolyGlueData] = ["noon": try PolyGlueData.copy(Foundation.Data([7]))]
        shelved["dawn"] = album["dawn"]
        return shelved
    }

    // Keeps the shared photo C++ passed after the operation ends, and answers with a new photo one brighter.
    func develop(photo: PolyGlueData) async throws -> PolyGlueData {
        developed.withLock { $0 = photo }
        return try PolyGlueData.copy(Foundation.Data(try photo.bytes().map { $0 + 1 }))
    }

    // Keeps the shared photos of the proofs C++ passed after the operation ends, and answers with the last proof mounted.
    func mount(proofs: [Proof]) async throws -> Proof? {
        kept.withLock { $0.append(contentsOf: proofs.map(\.photo)) }
        return proofs.last.map { Proof(photo: $0.photo, caption: $0.caption + " mounted") }
    }
}
