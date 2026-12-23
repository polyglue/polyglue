package conformance.pairs.kotlin

import conformance.pairs.BuyerPage
import conformance.pairs.Level
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.support.CancellationToken
import polyglue.support.kotlin.PolyGlueResult
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

/** The partner that Kotlin implements for async operations and streams. */
internal class KotlinFlowPartner : FlowPartner {
    private val models = KotlinModelPartner()
    private val gate = Channel<Unit>(Channel.UNLIMITED)
    private val produced = AtomicInteger()

    @Volatile
    private var running = false

    @Volatile
    private var streaming = false

    override suspend fun answerCount(value: Int): Int = later { value + 1 }

    override suspend fun answerNames(value: List<String>): List<String> = later { models.nextNames(value) }

    override suspend fun answerPage(value: BuyerPage): BuyerPage = later { models.nextPage(value) }

    override suspend fun answerNote(value: String?): String? = later { models.nextNote(value) }

    override suspend fun answerOutcome(value: PolyGlueResult<String, Level>): PolyGlueResult<String, Level> = later { models.nextOutcome(value) }

    override suspend fun answerCounter(label: String): Counter = later { KotlinCounter(label, 0) }

    override suspend fun answerStep(amount: Int): Step = later { { value: Int -> value + amount } }

    override suspend fun answerNothing() = later { }

    // A thread of its own calls the step, because a dispatcher may choose the thread that started the operation.
    override suspend fun callFromThread(step: Step, value: Int): Int = suspendCancellableCoroutine { answer ->
        thread { answer.resumeWith(runCatching { step(value) }) }
    }

    override suspend fun answerAtOnce(value: Int): Int = value

    override suspend fun answerWhenOpen(value: Int): Int {
        gate.receive()
        return value
    }

    override fun open() {
        gate.trySend(Unit).getOrThrow()
    }

    override suspend fun fail(): Int = later { error("The Kotlin partner fails") }

    override suspend fun runEndlessly(token: CancellationToken): Int {
        running = true

        try {
            while (!token.isCancelled) {
                delay(1)
            }
        } finally {
            running = false
        }

        throw CancellationException("The caller cancelled the token")
    }

    override fun isRunning(): Boolean = running

    override fun streamNumbers(count: Int): Flow<Int> = flow { repeat(count) { emit(it) } }

    override fun streamEndlessly(): Flow<Int> {
        produced.set(0)
        streaming = true
        return flow {
            try {
                while (true) {
                    emit(produced.get())
                    produced.incrementAndGet()
                }
            } finally {
                streaming = false
            }
        }
    }

    override fun isStreaming(): Boolean = streaming

    override fun producedCount(): Int = produced.get()

    override fun streamAndFail(): Flow<Int> = flow {
        emit(0)
        emit(1)
        error("The Kotlin partner fails")
    }

    private suspend fun <T> later(work: () -> T): T {
        delay(1)
        return work()
    }
}
