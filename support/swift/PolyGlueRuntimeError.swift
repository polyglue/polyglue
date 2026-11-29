public struct PolyGlueRuntimeError: Swift.Error {
    public let status: Swift.UInt32

    public init(status: Swift.UInt32) {
        self.status = status
    }
}
