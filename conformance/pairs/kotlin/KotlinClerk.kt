package conformance.pairs.kotlin

/** The clerk that Kotlin implements. */
internal class KotlinClerk(private val number: Int) : Clerk {
    override fun name(): String = "kotlin:$number"
}
