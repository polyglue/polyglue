import Foundation
import Pairs
import PolyGlue

/// Bytes that count up from the first one, and their sum.
enum SwiftBytes {
    static func range(_ first: Int32, _ size: Int32) -> Data {
        Data((first..<first + size).map { UInt8(truncatingIfNeeded: $0) })
    }

    static func create(_ first: Int32, _ size: Int32) throws -> PolyGlueData {
        let data = try PolyGlueData.allocate(count: Int(size))
        try write(range(first, size), to: data)
        return data
    }

    static func write(_ bytes: Data, to data: PolyGlueData) throws {
        try data.withUnsafeMutableBytes { $0.copyBytes(from: bytes) }
    }

    static func are(_ data: PolyGlueData, _ first: Int32, _ size: Int32) throws -> Bool {
        try data.bytes() == range(first, size)
    }

    static func sum(_ bytes: Data) -> UInt32 {
        bytes.reduce(0) { $0 + UInt32($1) }
    }
}
