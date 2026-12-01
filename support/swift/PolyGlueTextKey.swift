// Swift String equality follows Unicode canonical equivalence, so "\u{E9}" and "e\u{301}" would merge into one set element or map key. Every language compares text keys by their exact Unicode scalars, which is byte equality of their UTF-8, so a text key keeps that equality and hash.
public struct PolyGlueTextKey: Swift.Hashable, Swift.Sendable, Swift.Comparable, Swift.ExpressibleByStringLiteral, Swift.CustomStringConvertible {
    public let text: Swift.String

    public init(_ text: Swift.String) {
        self.text = text
    }

    public init(stringLiteral value: Swift.String) {
        self.text = value
    }

    public var description: Swift.String {
        text
    }

    public static func == (left: PolyGlueTextKey, right: PolyGlueTextKey) -> Swift.Bool {
        left.text.utf8.elementsEqual(right.text.utf8)
    }

    public static func < (left: PolyGlueTextKey, right: PolyGlueTextKey) -> Swift.Bool {
        left.text.utf8.lexicographicallyPrecedes(right.text.utf8)
    }

    public func hash(into hasher: inout Swift.Hasher) {
        for byte in text.utf8 {
            hasher.combine(byte)
        }

        hasher.combine(text.utf8.count)
    }
}
