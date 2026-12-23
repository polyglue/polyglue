package conformance.pairs.kotlin

import conformance.pairs.Buyer
import conformance.pairs.BuyerPage
import conformance.pairs.Level
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.take
import kotlinx.coroutines.flow.toList
import kotlinx.coroutines.runBlocking
import polyglue.support.CancellationSource
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.PolyGlueResult
import java.util.concurrent.atomic.AtomicReference

/** Awaits the operations and reads the streams of a partner from Kotlin and records each passed case. */
internal class KotlinFlowConsumer(private val partner: FlowPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify(): Unit = runBlocking(Dispatchers.Default) {
        verifyCategories()
        verifyThread()
        verifyCompletion()
        verifyCancellation()
        verifyEnds()
        verifyDemand()
    }

    private suspend fun verifyCategories() {
        val rules = KotlinModelPartner()
        val names = listOf("a", "b")
        val page = BuyerPage(listOf(Buyer("a", Level.LOW)), 41)
        val outcome = PolyGlueResult.Success("fine")
        val values = partner.answerCount(5) == 6 && partner.answerNames(names) == rules.nextNames(names) && partner.answerPage(page) == rules.nextPage(page)
        val wrapped = partner.answerNote(null) == "found" && partner.answerNote("found") == null && partner.answerOutcome(outcome) == rules.nextOutcome(outcome)
        val references = partner.answerCounter("late").add(6) == 6 && partner.answerStep(30)(3) == 33
        partner.answerNothing()
        requireAsync(values && wrapped && references, "every-return-category")
    }

    private suspend fun verifyThread() {
        val caller = Thread.currentThread()
        val thread = AtomicReference<Thread>()
        val answer = partner.callFromThread({ value ->
            thread.set(Thread.currentThread())
            value + 10
        }, 8)
        recorder.require(answer == 18 && thread.get() != null && thread.get() != caller, "callbacks.callback.thread-affinity", "callback-and-stream")
    }

    private suspend fun CoroutineScope.verifyCompletion() {
        requireAsync(partner.answerAtOnce(7) == 7, "inline-completion")
        val delayed = async { partner.answerWhenOpen(8) }
        delay(20)
        val early = delayed.isCompleted
        partner.open()
        requireAsync(!early && delayed.await() == 8, "delayed-completion")
        requireAsync(failure { partner.fail() } == PolyGlueStatus.ProviderFailed, "error")
    }

    private suspend fun CoroutineScope.verifyCancellation() {
        val first = CancellationSource()
        val call = async { partner.runEndlessly(first.token()) }
        var started = becomes { partner.isRunning() }
        call.cancelAndJoin()
        first.cancel()
        val cancelled = started && call.isCancelled && becomes { !partner.isRunning() }
        val second = CancellationSource()
        val endless = async { failure { partner.runEndlessly(second.token()) } }
        started = becomes { partner.isRunning() }
        second.cancel()
        requireAsync(cancelled && started && endless.await() == PolyGlueStatus.Cancelled && becomes { !partner.isRunning() }, "cancellation")
    }

    private suspend fun verifyEnds() {
        requireStream(partner.streamNumbers(100).toList() == List(100) { it }, "ordering")
        val items = mutableListOf<Int>()
        val status = failure { partner.streamAndFail().collect { items += it } }
        requireStream(items == listOf(0, 1).take(items.size) && status == PolyGlueStatus.ProviderFailed, "terminal-state")
    }

    // A flow asks for one number at a time, so the partner can be at most two numbers ahead of a slow collector.
    private suspend fun verifyDemand() {
        val items = mutableListOf<Int>()
        var close = true
        var streamed = false
        partner.streamEndlessly().take(6).collect {
            items += it
            delay(30)
            close = close && partner.producedCount() <= items.size + 2
            streamed = partner.isStreaming()
        }
        requireStream(close, "backpressure")
        requireStream(items == List(6) { it }, "slow-consumer")
        requireStream(streamed && becomes { !partner.isStreaming() }, "cancellation")
    }

    // Waits up to ten seconds until the condition holds.
    private suspend fun becomes(condition: () -> Boolean): Boolean {
        repeat(10_000) {
            if (condition()) {
                return true
            }

            delay(1)
        }

        return false
    }

    private suspend fun failure(operation: suspend () -> Unit): PolyGlueStatus {
        try {
            operation()
        } catch (error: PolyGlueRuntimeError) {
            return error.status
        }

        return PolyGlueStatus.Ok
    }

    private fun requireAsync(condition: Boolean, name: String) = recorder.require(condition, "async.async.$name", "async")

    private fun requireStream(condition: Boolean, name: String) = recorder.require(condition, "streams.stream.$name", "callback-and-stream")
}
