// The errors the app's adapters throw for a point outside the map and a negative distance.
public enum MapError: Swift.Error, Swift.CustomStringConvertible {
    case outsideMap
    case negativeDistance

    public var description: Swift.String {
        switch self {
        case .outsideMap: "The point is outside the map"
        case .negativeDistance: "The distance is negative"
        }
    }
}
