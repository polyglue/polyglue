public enum PolyGlueVoidResult<Failure: Swift.Sendable>: Swift.Sendable {
    case success
    case failure(Failure)
}
