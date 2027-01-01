// A check that did not hold, named by what it checked.
struct CheckFailure: Swift.Error, Swift.CustomStringConvertible {
    let what: Swift.String

    var description: Swift.String {
        "The check failed: \(what)"
    }
}
