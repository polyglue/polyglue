package polyglue.example

import java.net.URI
import java.util.concurrent.CompletableFuture
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry
import sample.blocking.kotlin.BlockingHttpClient
import sample.blocking.kotlin.NativeThread

/** Calls the blocking client inside withContext on an injected single-thread dispatcher while a heartbeat coroutine runs on the main event loop. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the loop never waited on the request. */
fun main(arguments: Array<String>) {
    require(arguments.size == 1) { "usage: BlockingCheck <fixture port>" }
    System.loadLibrary("jvm_checks")
    val url = "http://127.0.0.1:${arguments[0]}/delay"
    val client = BlockingHttpClient.create()
    val mainThread = NativeThread.current()
    val blockingDispatcher = Executors.newSingleThreadExecutor().asCoroutineDispatcher()
    var heartbeats = 0

    val (before, reply, after) = blockingDispatcher.use { dispatcher ->
        runBlocking {
            val heartbeat = launch {
                while (true) {
                    heartbeats += 1
                    delay(10)
                }
            }

            val outcome = withContext(dispatcher) { Triple(NativeThread.current(), client.requestBlocking(url), NativeThread.current()) }
            heartbeat.cancel()
            outcome
        }
    }

    val sameThread = reply.thread == before && after == before && before != mainThread
    check(reply.status == 200 && reply.body.decodeToString() == "late" && sameThread && heartbeats >= 3) { "Kotlin blocking worker failed: ${reply.status}, $heartbeats heartbeats" }

    val refused = runCatching { client.requestBlocking("http://127.0.0.1:1/delay") }.exceptionOrNull()
    check(refused is PolyGlueRuntimeError && refused.status == PolyGlueStatus.ProviderFailed && refused.details?.message == "The connection was refused") { "Kotlin blocking worker failed: $refused" }
    verifyClose(client, "http://127.0.0.1:${arguments[0]}")
    println("Kotlin blocking worker passed")
}

// Kotlin closes while C++ is blocked inside a call that holds a lambda. The close waits, the late lambda never runs, and the blocked call returns with the failure.
private fun verifyClose(client: BlockingHttpClient, server: String) {
    val reports = AtomicInteger()
    val blocked = CompletableFuture<PolyGlueStatus>()
    thread { blocked.complete(status { client.requestReporting("$server/hold") { reports.incrementAndGet() > 0 } }) }

    client.requestBlocking("$server/held")
    val closing = status { ServiceRegistry.close(50) }
    // A closing Kotlin starts no call, so the JVM itself releases the held request.
    val refused = status { client.requestBlocking("$server/release") }
    URI("$server/release").toURL().readBytes()
    val outcome = blocked.get()
    val closed = status { ServiceRegistry.close(5000) }
    check(closing == PolyGlueStatus.DrainPending && refused == PolyGlueStatus.ClosedAttachment && outcome == PolyGlueStatus.ClosedAttachment && closed == PolyGlueStatus.Ok && reports.get() == 0) { "Kotlin close during a blocked call failed: $closing, $refused, $outcome, $closed, $reports" }

    // The next client attaches Kotlin again. It closes Kotlin from inside its own call, which ends at the time limit instead of waiting for itself.
    val pending = BlockingHttpClient.create().requestReporting("$server/hello") { reply -> reply == 200 && status { ServiceRegistry.close(50) } == PolyGlueStatus.DrainPending }
    check(pending && status { ServiceRegistry.close(5000) } == PolyGlueStatus.Ok) { "Kotlin close inside a callback failed: $pending" }
}

private fun status(action: () -> Unit): PolyGlueStatus = try {
    action()
    PolyGlueStatus.Ok
} catch (failure: PolyGlueRuntimeError) {
    failure.status
}
