package polyglue.example

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.example.shelter.Collar
import polyglue.example.shelter.Groomer
import polyglue.example.shelter.Leash
import polyglue.example.shelter.Proof
import polyglue.example.shelter.Setup
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.Walker
import polyglue.example.shelter.clear
import polyglue.example.shelter.get
import polyglue.example.shelter.set
import polyglue.support.PolyGlueData
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

// Ends the operations of Kotlin implementations the hard way: their caller leaves, they fail, or their value refuses to cross half way. A groomer that C++ hands back crosses native code twice, so Kotlin plays both sides.
internal object AsyncLifecycleChecks {
    private const val NOT_TEXT = "\uD800"

    fun verify() = runBlocking {
        val before = settled()
        verifyDeparture()

        val hurt = failure { relay(OddGroomer { error("The dog ran away") }).groom("rex") }
        check(hurt.status == PolyGlueStatus.ProviderFailed && hurt.details?.operation == "shelter.Groomer.groom" && hurt.details?.phase == "provider" && hurt.message == "The dog ran away") { "A failed coroutine reaches its caller with its operation and message, not $hurt" }
        check(Setup.failed(OddGroomer { error("The dog ran away") }) == "shelter.Groomer.groom|provider|The dog ran away") { "C++ reads the operation, phase and message of a failed coroutine" }
        val late = failure { relay(OddGroomer { withTimeout(20) { awaitCancellation() } }).groom("rex") }
        check(late.status == PolyGlueStatus.DeadlineExceeded && late.message.orEmpty().contains("20 ms")) { "A coroutine that runs out of its own time fails with a deadline, not $late" }

        val released = relay(OddGroomer())
        released.release()
        check(failure { released.groom("rex") }.status == PolyGlueStatus.StaleHandle) { "A call through a released reference fails" }

        // The first part of each value already gave its owner token away when the text after it refuses to cross.
        check(failure { relay(OddGroomer(proof = Proof(PolyGlueData.copyOf(byteArrayOf(1)), NOT_TEXT))).mount(emptyList()) }.status == PolyGlueStatus.InvalidDescriptor) { "A proof whose caption is not text fails the call" }
        ServiceRegistry.set(Walker::class, OddWalker(leash = Leash(listOf(Collar(KotlinPup(), "max"), Collar(KotlinPup(), NOT_TEXT)))))
        check(failure { ServiceRegistry.get(Walker::class).tie(Leash(emptyList())) }.status == PolyGlueStatus.InvalidDescriptor) { "A collar whose tag is not text fails the call" }
        ServiceRegistry.clear(Walker::class)

        // The collector releases the proxies of the groomers. An owner token that nobody took over stays alive whatever it frees.
        withTimeout(10_000) {
            while (settled().any { (kind, count) -> count > before.getValue(kind) }) {
                delay(5)
            }
        }
    }

    // Counts the native objects once the collector released what nothing uses any more, so what an earlier check left cannot hide a leak. Before Android 15, System.gc() may only note the request, and the runtime call always collects.
    private suspend fun settled(): Map<String, Long> {
        var counted = Shelter.objects()

        repeat(5) {
            Runtime.getRuntime().gc()
            delay(20)
            counted = Shelter.objects()
        }

        return counted
    }

    private suspend fun verifyDeparture() {
        val started = CompletableDeferred<Unit>()
        val stopped = CompletableDeferred<Unit>()
        val groomer = relay(
            OddGroomer {
                started.complete(Unit)

                try {
                    awaitCancellation()
                } finally {
                    stopped.complete(Unit)
                }
            },
        )
        val grooming = CoroutineScope(Dispatchers.Default).launch { groomer.groom("rex") }
        withTimeout(5_000) { started.await() }
        grooming.cancel()
        withTimeout(5_000) { stopped.await() }
    }

    private fun relay(groomer: Groomer): Groomer = Setup.relay(groomer)

    private suspend fun failure(call: suspend () -> Unit): PolyGlueRuntimeError {
        try {
            call()
        } catch (error: PolyGlueRuntimeError) {
            return error
        }

        error("The call must fail")
    }
}
