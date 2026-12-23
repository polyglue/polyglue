package polyglue.example

import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.awaitCancellation
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.toList
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.example.shelter.Shelter
import polyglue.example.shelter.Walker
import polyglue.example.shelter.clear
import polyglue.example.shelter.get
import polyglue.example.shelter.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

// Ends the streams of Kotlin flows while they wait. A walker read through its service slot crosses native code twice, so Kotlin plays the producer and the reader of one stream.
internal object StreamLifecycleChecks {
    fun verify() = runBlocking {
        val streams = Shelter.objects().getValue("streams")
        val started = CompletableDeferred<Unit>()
        val stopped = CompletableDeferred<Unit>()
        val idle = names(
            flow {
                try {
                    emit("rex")
                    awaitCancellation()
                } finally {
                    stopped.complete(Unit)
                }
            },
        )
        val reading = CoroutineScope(Dispatchers.Default).launch { idle.collect { started.complete(Unit) } }
        withTimeout(5_000) { started.await() }
        reading.cancel()
        withTimeout(5_000) { stopped.await() }

        val late = names(flow { withTimeout(50) { delay(60_000) } })
        val failure = runCatching { withTimeout(5_000) { late.toList() } }.exceptionOrNull()
        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.DeadlineExceeded && failure.message.orEmpty().contains("50 ms")) { "A flow that runs out of its own time fails with a deadline instead of a cancellation, not $failure" }

        // The collector can release a stream an earlier check left meanwhile, so fewer streams than before are fine.
        withTimeout(5_000) {
            while (Shelter.objects().getValue("streams") > streams) {
                delay(5)
            }
        }
    }

    private fun names(names: Flow<String>): Flow<String> {
        ServiceRegistry.set(Walker::class, OddWalker(names))
        val read = ServiceRegistry.get(Walker::class).names()
        ServiceRegistry.clear(Walker::class)
        return read
    }
}
