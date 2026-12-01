// The operation, phase and safe message that explain a failed call across languages.
public struct PolyGlueErrorDetails: Swift.Sendable, Swift.Equatable {
    public let operation: Swift.String
    public let phase: Swift.String
    public let message: Swift.String

    public init(operation: Swift.String, phase: Swift.String, message: Swift.String) {
        self.operation = operation
        self.phase = phase
        self.message = message
    }
}
