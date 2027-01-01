package polyglue.example

import polyglue.example.shelter.Dog

// A Kotlin pup that a Kotlin walker adds to the pack it gathers.
internal class KotlinPup : Dog {
    override fun name(): String = "pup"

    override fun name(formal: Boolean): String = if (formal) "Sir pup" else "pup"

    override fun legs(): Int = 4

    override fun bark(times: Int): String = List(times) { "yip" }.joinToString(" ")
}
