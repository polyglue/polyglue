package polyglue.example

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.cancel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.runBlocking
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry
import sample.transport.kotlin.HttpRequest
import sample.transport.kotlin.HttpTransport
import sample.transport.kotlin.TransportFixture
import sample.transport.kotlin.get
import sample.transport.kotlin.set

/** C++ drives the fixture cases through the Kotlin transport in the service slot, which runs its fetches in its own scope. */
fun main(arguments: Array<String>) {
    require(arguments.size == 1) { "usage: TransportCheck <fixture port>" }
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    try {
        val transport = KotlinHttpTransport()
        ServiceRegistry.set(HttpTransport::class, transport, scope)
        val cases = runBlocking {
            val cases = TransportFixture.verify(arguments[0].toInt())
            verifyCapture(arguments[0].toInt())
            verifyReplacement(transport, arguments[0].toInt())
            cases
        }
        println("Kotlin HTTP transport passed: $cases")
    } finally {
        scope.cancel()
    }
}

// The call copies its arguments before it first suspends, so a later change of the array never reaches the transport.
private suspend fun verifyCapture(port: Int) = coroutineScope {
    val body = byteArrayOf(1, 2, 3)
    val reply = async(start = CoroutineStart.UNDISPATCHED) { ServiceRegistry.get(HttpTransport::class).fetch(HttpRequest("http://127.0.0.1:$port/echo", "POST", emptyList()), body) }
    body.fill(9)
    check(reply.await().body.contentEquals(byteArrayOf(1, 2, 3))) { "Kotlin changed the body of a fetch that already started" }
}

// Kotlin closes while one of its fetches is in flight. The C++ transport that took its place answers meanwhile, and the fetch still ends with its reply.
private suspend fun verifyReplacement(transport: KotlinHttpTransport, port: Int) {
    TransportFixture.replaceDuringFetch(port)
    val closing = close(50)
    val replaced = TransportFixture.fetchText("replacement")
    transport.fetch(HttpRequest("http://127.0.0.1:$port/release", "GET", emptyList()), null)
    val held = TransportFixture.finishFetch()
    val closed = close(5000)
    check(closing == PolyGlueStatus.DrainPending && replaced == "replacement" && held == "held" && closed == PolyGlueStatus.Ok) { "Kotlin transport replacement failed: $closing, $replaced, $held, $closed" }
}

private fun close(timeoutMillis: Long): PolyGlueStatus = try {
    ServiceRegistry.close(timeoutMillis)
    PolyGlueStatus.Ok
} catch (failure: PolyGlueRuntimeError) {
    failure.status
}
