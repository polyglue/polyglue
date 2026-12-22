// The error the app's GeoPoint adapter throws for a point outside the map.
public enum MapError: Swift.Error, Swift.CustomStringConvertible {
    case outsideMap

    public var description: Swift.String {
        "The point is outside the map"
    }
}
