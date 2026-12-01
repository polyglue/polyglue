public struct PolyGlueRuntimeError: Swift.Error, Swift.CustomStringConvertible {
    public let status: PolyGlueStatus
    public let details: PolyGlueErrorDetails?

    public init(_ status: PolyGlueStatus, details: PolyGlueErrorDetails? = nil) {
        self.status = status
        self.details = details
    }

    // A code from the C ABI keeps its status, and a code outside the ABI range is an internal error, because the ABI gives it no other meaning.
    public init(code: Swift.UInt32, details: PolyGlueErrorDetails? = nil) {
        self.status = PolyGlueStatus(rawValue: code) ?? .internalError
        self.details = details
    }

    public var code: Swift.UInt32 {
        status.rawValue
    }

    // The safe message explains the failure when the failing side published one.
    public var description: Swift.String {
        if let message = details?.message, !message.isEmpty {
            return message
        }

        return "PolyGlue status \(status) (\(code))"
    }
}
