package polyglue.example

import polyglue.example.shelter.Aviary

// A Kotlin aviary is a resident, a synchronous interface, so it answers its name at once and sings asynchronously.
internal class KotlinAviary : Aviary {
    override fun name(): String = "aviary"

    override suspend fun sing(): String = "tweet"
}
