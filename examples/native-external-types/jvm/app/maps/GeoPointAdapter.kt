package app.maps

import geo.GeoPointValue

// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions. Java calls the same functions as static methods.
object GeoPointAdapter {
    @JvmStatic
    fun toRepresentation(value: GeoPoint): GeoPointValue {
        validate(value.latitude, value.longitude)

        return GeoPointValue(value.latitude, value.longitude)
    }

    @JvmStatic
    fun fromRepresentation(value: GeoPointValue): GeoPoint {
        validate(value.latitude(), value.longitude())

        return GeoPoint(value.latitude(), value.longitude())
    }

    private fun validate(latitude: Double, longitude: Double) {
        require(latitude.isFinite() && latitude in -90.0..90.0) { "The point is outside the map" }
        require(longitude.isFinite() && longitude in -180.0..180.0) { "The point is outside the map" }
    }
}
