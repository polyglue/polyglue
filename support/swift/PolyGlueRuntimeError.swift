import PolyGlueNativeABI

public struct PolyGlueRuntimeError: Swift.Error, Swift.CustomStringConvertible {
    public let status: Swift.UInt32

    public init(status: Swift.UInt32) {
        self.status = status
    }

    public var name: Swift.String {
        guard let name = polyglue_status_name(status) else {
            return "UNKNOWN_STATUS"
        }

        return Swift.String(cString: name)
    }

    public var description: Swift.String {
        "PolyGlue status \(name) (\(status))"
    }
}
