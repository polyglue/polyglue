// A check that did not hold, named so the failure says which one.
struct CheckFailure: Error, CustomStringConvertible {
    let what: String

    var description: String {
        "The check failed: \(what)"
    }
}
