import Foundation
import polyglue

/// Owns one reference to shared native bytes (section 12). Keeping or passing the reference never copies the bytes, and reading or writing happens only inside a scoped lease.
public final class PolyGlueData: @unchecked Swift.Sendable {
    private let handle: polyglue_token

    package init(taking owner: polyglue_token) {
        handle = owner
    }

    package convenience init(retaining owner: polyglue_token) throws {
        var retained = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_data_retain(owner, &retained, nil))
        self.init(taking: retained)
    }

    deinit {
        precondition(polyglue_data_release(handle, nil) == POLYGLUE_OK)
    }

    /// New zero-filled storage of the given size, owned by the process runtime.
    public static func allocate(count: Swift.Int) throws -> PolyGlueData {
        var owner = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_data_allocate(try ServiceRegistry.context(), Swift.UInt64(count), &owner, nil))
        return PolyGlueData(taking: owner)
    }

    /// An explicit snapshot of the bytes. The runtime counts it as one copy.
    public static func copy(_ bytes: Foundation.Data) throws -> PolyGlueData {
        let context = try ServiceRegistry.context()
        var owner = polyglue_token()

        let status = PolyGlueSupport.Values.withView(bytes) { view in
            polyglue_data_copy(context, view, &owner, nil)
        }

        try PolyGlueSupport.Provider.check(status)
        return PolyGlueData(taking: owner)
    }

    /// The copies the runtime has made since the process started, and their total size in bytes.
    public static func copyCount() -> (copies: Swift.UInt64, bytes: Swift.UInt64) {
        var copies: Swift.UInt64 = 0
        var bytes: Swift.UInt64 = 0
        polyglue_data_copy_count(&copies, &bytes)
        return (copies, bytes)
    }

    public func count() throws -> Swift.Int {
        var size: Swift.UInt64 = 0
        try PolyGlueSupport.Provider.check(polyglue_data_size(handle, &size, nil))
        return Swift.Int(size)
    }

    /// A reference to a range of the same storage, so the bytes are not copied.
    public func slice(offset: Swift.Int, count: Swift.Int) throws -> PolyGlueData {
        var slice = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_data_slice(handle, Swift.UInt64(offset), Swift.UInt64(count), &slice, nil))
        return PolyGlueData(taking: slice)
    }

    /// Reads the bytes in place while a read lease pins them. The pointer is only valid inside the body.
    public func withUnsafeBytes<Output>(_ body: (Swift.UnsafeRawBufferPointer) throws -> Output) throws -> Output {
        try PolyGlueSupport.DataAccess.read(handle, body)
    }

    /// Writes the bytes in place while an exclusive lease pins them. The pointer is only valid inside the body.
    public func withUnsafeMutableBytes<Output>(_ body: (Swift.UnsafeMutableRawBufferPointer) throws -> Output) throws -> Output {
        try PolyGlueSupport.DataAccess.write(handle, body)
    }

    /// An explicit copy of the bytes into independent Data.
    public func bytes() throws -> Foundation.Data {
        try withUnsafeBytes { Foundation.Data($0) }
    }

    package func borrow() -> polyglue_token {
        handle
    }
}
