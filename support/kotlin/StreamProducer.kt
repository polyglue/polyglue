package polyglue.support.kotlin

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.job
import kotlinx.coroutines.launch
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.StreamSink

// Pumps the Flow a Kotlin implementation returned into a new native stream, whose source native code owns. The pump offers each item only when the subscriber has demand, and its job is cancelled as soon as the subscriber leaves, also while the flow waits for its own source.
internal object StreamProducer {
    private const val OK = 0
    private const val CANCELLED = 14
    private const val NOT_READY = 16

    // Each pump belongs to the native stream it feeds, which ends it when its subscriber cancels, so pumps run in a scope of their own on the default dispatcher.
    private val pumps = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    // Returns the source ticket that native code takes over, after starting the pump.
    internal fun <T> produce(items: Flow<T>, offer: StreamSink.Offer<T>): LongArray {
        val source = LongArray(4)
        val sink = StreamSink.create(source)
        pumps.launch { pump(sink, items, offer) }
        return source
    }

    // A cancelled subscriber already ended the stream, so only a producer that finished or failed ends it. A failure passes its message to the reader, keeping the status of a PolyGlueRuntimeError, and any other failure is a provider failure.
    private suspend fun <T> pump(sink: StreamSink, items: Flow<T>, offer: StreamSink.Offer<T>) {
        var status = OK
        var failure: Throwable? = null

        try {
            PolyGlueRuntimeError.check(sink.watchCancel(CallerDeparture(currentCoroutineContext().job)))

            items.collect { item ->
                var offered = sink.offer(offer, item)

                while (offered == NOT_READY) {
                    ready(sink)
                    offered = sink.offer(offer, item)
                }

                if (offered == CANCELLED) {
                    throw Stopped()
                }

                PolyGlueRuntimeError.check(offered)
            }
        } catch (_: Stopped) {
            status = CANCELLED
        } catch (error: TimeoutCancellationException) {
            failure = ProviderDeadline.failure(error)
        } catch (_: CancellationException) {
            status = CANCELLED
        } catch (error: Throwable) {
            failure = error
        } finally {
            if (failure != null) {
                sink.fail(failure)
            } else {
                sink.end(status)
            }

            PolyGlueRuntimeError.check(sink.release())
        }
    }

    // Suspends until the producer has demand or its subscriber goes away. The notification may arrive on any thread, before the watch returns too.
    private suspend fun ready(sink: StreamSink) {
        val events = Channel<Unit>(Channel.CONFLATED)
        PolyGlueRuntimeError.check(sink.watch(StreamWake(events)))
        events.receive()
    }

    // Leaves the collection of a flow whose subscriber cancelled.
    private class Stopped : RuntimeException()
}
