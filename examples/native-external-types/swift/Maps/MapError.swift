// The errors the app's adapters throw for a point outside the map, a negative distance and a marker without a title.
public enum MapError: Swift.Error, Swift.CustomStringConvertible {
    case outsideMap
    case negativeDistance
    case untitledMarker

    public var description: Swift.String {
        switch self {
        case .outsideMap: "The point is outside the map"
        case .negativeDistance: "The distance is negative"
        case .untitledMarker: "The marker has no title"
        }
    }
}
