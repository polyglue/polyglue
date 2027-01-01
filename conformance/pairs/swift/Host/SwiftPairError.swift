/// A failure of the Swift host, with the reason that the process prints.
struct SwiftPairError: Error, CustomStringConvertible {
    let description: String

    init(_ description: String) {
        self.description = description
    }
}
