package conformance.pairs.kotlin

/** A counter that Kotlin implements. */
internal class KotlinCounter(private val label: String, start: Int) : Counter {
    var total: Int = start
        private set

    override fun label(): String = label

    override fun add(amount: Int): Int {
        total += amount
        return total
    }
}
