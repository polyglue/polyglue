package conformance.hosts.kotlin

import conformance.hosts.Mark
import conformance.pairs.MarkValue

/** Converts between the mark of the app and its representation for Kotlin, and rejects a negative weight in both directions. */
public object KotlinMarkAdapter {
    public fun toRepresentation(value: Mark): MarkValue = MarkValue(value.label(), validated(value.weight()))

    public fun fromRepresentation(value: MarkValue): Mark = Mark(value.label(), validated(value.weight()))

    private fun validated(weight: Double): Double {
        require(weight >= 0) { "The weight is negative" }

        return weight
    }
}
