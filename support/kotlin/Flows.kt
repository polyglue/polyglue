package polyglue.support.kotlin

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.job
import kotlinx.coroutines.launch
import polyglue.support.NativeStream
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.StreamSink

/** Connects the flows of Kotlin with native streams. Native code calls these functions. */
internal object Flows {
    // Each pump belongs to the native stream it fills, which stops it when its reader leaves, so pumps run in a scope of their own.
    private val pumps = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    /** Collects a native stream one item at a time. A stream has one reader, so a second collection fails. */
    @JvmStatic
    fun read(stream: NativeStream): Flow<Any?> = flow {
        val events = Channel<Unit>(Channel.CONFLATED)
        stream.subscribe()

        try {
            stream.request(1)
            var item = stream.next()

            while (item !== NativeStream.END) {
                if (item === NativeStream.PENDING) {
                    stream.watch { events.trySend(Unit) }
                    events.receive()
                } else {
                    emit(item)
                    stream.request(1)
                }

                item = stream.next()
            }
        } finally {
            // A collector that stops early leaves the stream, so the producer stops too.
            stream.cancel()
            stream.release()
        }
    }

    /** Fills a native stream from a flow, one item each time its reader waits for more. */
    @JvmStatic
    fun write(items: Flow<*>, sink: StreamSink) {
        pumps.launch { pump(items, sink) }
    }

    private suspend fun pump(items: Flow<*>, sink: StreamSink) {
        val job = currentCoroutineContext().job
        val events = Channel<Unit>(Channel.CONFLATED)

        try {
            sink.onCancel { job.cancel() }

            items.collect { item ->
                while (!sink.offer(item)) {
                    sink.watch { events.trySend(Unit) }
                    events.receive()
                }
            }

            sink.end()
        } catch (error: Throwable) {
            val failure = SuspendCalls.failure(error)
            val left = failure is CancellationException || (failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.Cancelled)

            if (left) sink.cancel() else sink.fail(failure)
        }
    }
}
