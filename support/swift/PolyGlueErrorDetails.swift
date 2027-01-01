/// The operation, the phase and the safe message that explain a failed call across languages.
public struct PolyGlueErrorDetails: Sendable, Equatable {
    public let operation: String
    public let phase: String
    public let message: String

    public init(operation: String, phase: String, message: String) {
        self.operation = operation
        self.phase = phase
        self.message = message
    }
}
