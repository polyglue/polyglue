import Maps

// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions. It compiles into the generated Geo module, which declares GeoPointValue.
enum GeoPointAdapter {
    static func toRepresentation(_ value: GeoPoint) throws -> GeoPointValue {
        try validate(value.latitude, value.longitude)

        return GeoPointValue(latitude: value.latitude, longitude: value.longitude)
    }

    static func fromRepresentation(_ value: GeoPointValue) throws -> GeoPoint {
        try validate(value.latitude, value.longitude)

        return GeoPoint(latitude: value.latitude, longitude: value.longitude)
    }

    private static func validate(_ latitude: Swift.Double, _ longitude: Swift.Double) throws {
        guard latitude.isFinite, (-90.0...90.0).contains(latitude), longitude.isFinite, (-180.0...180.0).contains(longitude) else {
            throw MapError.outsideMap
        }
    }
}
