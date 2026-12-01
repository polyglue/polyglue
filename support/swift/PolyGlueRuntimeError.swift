public struct PolyGlueRuntimeError: Swift.Error, Swift.CustomStringConvertible {
    public let status: PolyGlueStatus

    public init(_ status: PolyGlueStatus) {
        self.status = status
    }

    // A code from the C ABI keeps its status, and a code outside the ABI range is an internal error, because the ABI gives it no other meaning.
    public init(code: Swift.UInt32) {
        self.status = PolyGlueStatus(rawValue: code) ?? .internalError
    }

    public var code: Swift.UInt32 {
        status.rawValue
    }

    public var description: Swift.String {
        "PolyGlue status \(status) (\(code))"
    }
}
