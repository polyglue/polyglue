package polyglue.example

import java.util.concurrent.Executors
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import sample.blocking.kotlin.BlockingHttpClient
import sample.blocking.kotlin.NativeThread

/** Calls the blocking client inside withContext on an injected single-thread dispatcher while a heartbeat coroutine runs on the main event loop. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the loop never waited on the request. */
fun main(arguments: Array<String>) {
    require(arguments.size == 1) { "usage: BlockingCheck <fixture port>" }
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
    println("Kotlin blocking worker passed")
}
