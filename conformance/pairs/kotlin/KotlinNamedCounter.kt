package conformance.pairs.kotlin

/** A counter with an owner that Kotlin implements. */
internal class KotlinNamedCounter(private val label: String, private val owner: String) : NamedCounter {
    private var total = 0

    override fun label(): String = label

    override fun owner(): String = owner

    override fun add(amount: Int): Int {
        total += amount
        return total
    }
}
