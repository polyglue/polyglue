package conformance.hosts.kotlin

import conformance.hosts.Distance

/** Converts between the distance of the app and its meters for Kotlin, and rejects a negative distance in both directions. */
public object KotlinDistanceAdapter {
    public fun toRepresentation(value: Distance): Double = validated(value.meters())

    public fun fromRepresentation(value: Double): Distance = Distance(validated(value))

    private fun validated(meters: Double): Double {
        require(meters >= 0) { "The distance is negative" }

        return meters
    }
}
