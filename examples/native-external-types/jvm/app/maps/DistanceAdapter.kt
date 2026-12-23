package app.maps

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions. It also refuses to read a distance longer than the equator, which the C++ adapter sends. Java calls the same functions as static methods.
object DistanceAdapter {
    @JvmStatic
    fun toRepresentation(value: Distance): Double = validated(value.meters)

    @JvmStatic
    fun fromRepresentation(value: Double): Distance {
        require(value <= 40_075_000.0) { "The distance is longer than the equator" }

        return Distance(validated(value))
    }

    private fun validated(meters: Double): Double {
        require(meters.isFinite() && meters >= 0.0) { "The distance is negative" }

        return meters
    }
}
