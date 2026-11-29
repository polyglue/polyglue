public enum PolyGlueResult<Success: Swift.Sendable, Failure: Swift.Sendable>: Swift.Sendable {
    case success(Success)
    case failure(Failure)
}
