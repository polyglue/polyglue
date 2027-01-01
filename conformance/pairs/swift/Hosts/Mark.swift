/// The mark that the Swift app already has.
public struct Mark: Equatable, Sendable {
    public let label: String
    public let weight: Double

    public init(label: String, weight: Double) {
        self.label = label
        self.weight = weight
    }
}
