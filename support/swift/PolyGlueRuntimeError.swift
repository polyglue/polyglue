/// A call between languages that failed.
public struct PolyGlueRuntimeError: Error, CustomStringConvertible {
    public let status: PolyGlueStatus
    public let details: PolyGlueErrorDetails?

    public init(_ status: PolyGlueStatus, details: PolyGlueErrorDetails? = nil) {
        self.status = status
        self.details = details
    }

    /// A code that no status has is an internal error.
    public init(code: UInt32, details: PolyGlueErrorDetails? = nil) {
        self.init(PolyGlueStatus(rawValue: code) ?? .internalError, details: details)
    }

    public var code: UInt32 {
        status.rawValue
    }

    /// The message of the side that failed, or the name of the status.
    public var description: String {
        if let message = details?.message, !message.isEmpty {
            return message
        }

        return "PolyGlue status \(status) (\(code))"
    }
}
