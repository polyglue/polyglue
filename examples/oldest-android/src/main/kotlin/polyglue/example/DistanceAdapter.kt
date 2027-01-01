package polyglue.example

object DistanceAdapter {
    fun toRepresentation(value: Distance): Double = value.meters

    fun fromRepresentation(value: Double): Distance {
        require(value >= 0) { "A distance cannot be negative" }
        return Distance(value)
    }
}
