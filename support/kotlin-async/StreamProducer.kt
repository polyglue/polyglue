package polyglue.support

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.launch

// Pumps the Flow a Kotlin implementation returned into a new native stream, whose source native code owns. The pump offers each item only when the subscriber has demand and stops when the subscriber cancels.
internal object StreamProducer {
    private const val OK = 0
    private const val PROVIDER_FAILED = 13
    private const val CANCELLED = 14
    private const val NOT_READY = 16

    // Each pump belongs to the native stream it feeds, which ends it when its subscriber cancels, so pumps run in a scope of their own on the default dispatcher.
    private val pumps = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    // Returns the source ticket that native code takes over, after starting the pump.
    internal fun <T> produce(items: Flow<T>, offer: (LongArray, T) -> Int): LongArray {
        val producer = LongArray(4)
        val source = LongArray(4)
        PolyGlueRuntimeError.check(nativeCreate(producer, source))
        pumps.launch { pump(producer, items, offer) }
        return source
    }

    // A cancelled subscriber already ended the stream, so only a producer that finished or failed ends it. A failure keeps the status of a PolyGlueRuntimeError, and any other failure is a provider failure.
    private suspend fun <T> pump(producer: LongArray, items: Flow<T>, offer: (LongArray, T) -> Int) {
        var status = OK

        try {
            items.collect { item ->
                var offered = offer(producer, item)

                while (offered == NOT_READY) {
                    ready(producer)
                    offered = offer(producer, item)
                }

                if (offered == CANCELLED) {
                    throw Stopped()
                }

                PolyGlueRuntimeError.check(offered)
            }
        } catch (_: Stopped) {
            status = CANCELLED
        } catch (_: CancellationException) {
            status = CANCELLED
        } catch (error: PolyGlueRuntimeError) {
            status = error.status.code
        } catch (_: Throwable) {
            status = PROVIDER_FAILED
        } finally {
            nativeEnd(producer, status)
            PolyGlueRuntimeError.check(nativeRelease(producer))
        }
    }

    // Suspends until the producer has demand or its subscriber goes away. The notification may arrive on any thread, before the watch returns too.
    private suspend fun ready(producer: LongArray) {
        val events = Channel<Unit>(Channel.CONFLATED)
        PolyGlueRuntimeError.check(nativeWatch(producer, StreamWake(events)))
        events.receive()
    }

    // Leaves the collection of a flow whose subscriber cancelled.
    private class Stopped : RuntimeException()

    @JvmStatic
    private external fun nativeCreate(producer: LongArray, source: LongArray): Int

    @JvmStatic
    private external fun nativeWatch(producer: LongArray, signal: StreamWake): Int

    @JvmStatic
    private external fun nativeEnd(producer: LongArray, status: Int): Int

    @JvmStatic
    private external fun nativeRelease(producer: LongArray): Int
}
