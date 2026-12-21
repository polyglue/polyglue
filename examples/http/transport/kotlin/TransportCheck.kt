package polyglue.example

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.runBlocking
import polyglue.support.kotlin.ServiceRegistry
import sample.transport.kotlin.HttpTransport
import sample.transport.kotlin.TransportFixture
import sample.transport.kotlin.clear
import sample.transport.kotlin.set

/** C++ drives the fixture cases through the Kotlin transport in the service slot, which runs its fetches in its own scope. */
fun main(arguments: Array<String>) {
    require(arguments.size == 1) { "usage: TransportCheck <fixture port>" }
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    try {
        ServiceRegistry.set(HttpTransport::class, KotlinHttpTransport(), scope)
        val cases = runBlocking { TransportFixture.verify(arguments[0].toInt()) }
        ServiceRegistry.clear(HttpTransport::class)
        println("Kotlin HTTP transport passed: $cases")
    } finally {
        scope.cancel()
    }
}
