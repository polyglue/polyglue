import Foundation
import polyglue

/// Bytes that several languages share. Keeping or passing the reference never copies them.
public final class PolyGlueData: Sendable {
    package let token: polyglue_token

    package init(adopting token: polyglue_token) {
        self.token = token
    }

    package convenience init(retaining token: polyglue_token) throws {
        var retained = polyglue_token()
        try Bridge.check { polyglue_data_retain(token, &retained, $0) }
        self.init(adopting: retained)
    }

    deinit {
        _ = polyglue_data_release(token, nil)
    }

    /// New bytes of the given size, filled with zeros.
    public static func allocate(count: Int) throws -> PolyGlueData {
        let scope = try Bridge.Attachment.context()
        let size = try size(count)
        var token = polyglue_token()
        try Bridge.check { polyglue_data_allocate(scope, size, &token, $0) }
        return PolyGlueData(adopting: token)
    }

    /// A copy of the given bytes.
    public static func copy(_ bytes: Data) throws -> PolyGlueData {
        let scope = try Bridge.Attachment.context()
        var token = polyglue_token()

        try Bridge.withMemory { memory in
            let view = Bridge.Bytes.write(bytes, memory)
            try Bridge.check { polyglue_data_copy(scope, view, &token, $0) }
        }

        return PolyGlueData(adopting: token)
    }

    /// The copies made since the process started, and their total size in bytes.
    public static func copyCount() -> (copies: UInt64, bytes: UInt64) {
        var copies: UInt64 = 0
        var bytes: UInt64 = 0
        polyglue_data_copy_count(&copies, &bytes)
        return (copies, bytes)
    }

    public func count() throws -> Int {
        var size: UInt64 = 0
        try Bridge.check { polyglue_data_size(token, &size, $0) }
        return Int(size)
    }

    /// A reference to a range of the same bytes.
    public func slice(offset: Int, count: Int) throws -> PolyGlueData {
        let start = try PolyGlueData.size(offset)
        let size = try PolyGlueData.size(count)
        var slice = polyglue_token()
        try Bridge.check { polyglue_data_slice(token, start, size, &slice, $0) }
        return PolyGlueData(adopting: slice)
    }

    /// Reads the bytes in place. The pointer is only valid inside the body.
    public func withUnsafeBytes<Output>(_ body: (UnsafeRawBufferPointer) throws -> Output) throws -> Output {
        let read: polyglue_data_reader = { cookie, view in
            Bridge.Access.enter(cookie, UnsafeMutableRawBufferPointer(start: UnsafeMutablePointer(mutating: view.data), count: Int(view.size)))
        }

        return try Bridge.Access.run({ try body(UnsafeRawBufferPointer($0)) }) { polyglue_data_read(token, read, $0, $1) }
    }

    /// Writes the bytes in place while no other code reads or writes them. The pointer is only valid inside the body.
    public func withUnsafeMutableBytes<Output>(_ body: (UnsafeMutableRawBufferPointer) throws -> Output) throws -> Output {
        let write: polyglue_data_writer = { cookie, view in
            Bridge.Access.enter(cookie, UnsafeMutableRawBufferPointer(start: view.data, count: Int(view.size)))
        }

        return try Bridge.Access.run(body) { polyglue_data_write(token, write, $0, $1) }
    }

    /// A copy of the bytes.
    public func bytes() throws -> Data {
        try withUnsafeBytes { Data($0) }
    }

    private static func size(_ value: Int) throws -> UInt64 {
        guard let size = UInt64(exactly: value) else {
            throw PolyGlueRuntimeError(.invalidArgument)
        }

        return size
    }
}
