import Foundation
import Synchronization
import Timeline

// A Swift retoucher. It reads and brightens the photos C++ lends it, keeps the shared photo it pins and prints new shared photos.
final class SwiftRetoucher: Retoucher, Sendable {
    let pinned = Mutex<PolyGlueData?>(nil)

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
}
