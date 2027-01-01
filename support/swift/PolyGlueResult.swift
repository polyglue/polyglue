/// A result whose error is a value and not a Swift `Error`, such as a text.
public enum PolyGlueResult<Success: Sendable, Failure: Sendable>: Sendable {
    case success(Success)
    case failure(Failure)
}

extension PolyGlueResult: Equatable where Success: Equatable, Failure: Equatable {}
extension PolyGlueResult: Hashable where Success: Hashable, Failure: Hashable {}
