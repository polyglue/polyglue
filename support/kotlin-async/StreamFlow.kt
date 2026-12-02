package polyglue.support

import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow

// Collects a native stream one item at a time: each item is requested only after the previous one reached the collector, and the collector suspends until the stream signals an event.
internal object StreamFlow {
    private const val ITEM = 1
    private const val END = 2

    // The flow owns the source until a collector subscribes, so the garbage collector releases the source of a flow that is dropped without being collected. Subscribing consumes the source, so a flow is collected once and a second collection fails with a stale handle.
    internal fun <T> flow(source: LongArray, take: (LongArray) -> StreamEvent<T>): Flow<T> {
        val owner = PolyGlueHandle(source, ::nativeRelease)
        return collect(owner, take)
    }

    private fun <T> collect(owner: PolyGlueHandle, take: (LongArray) -> StreamEvent<T>): Flow<T> = flow {
        val subscription = LongArray(4)
        PolyGlueRuntimeError.check(nativeSubscribe(owner.transfer(), subscription))
        val events = Channel<Unit>(Channel.CONFLATED)
        val wake = StreamWake(events)
        var ended = false

        try {
            PolyGlueRuntimeError.check(nativeRequest(subscription, 1))

            while (!ended) {
                val event = take(subscription)

                if (event.status == PolyGlueStatus.NotReady.code) {
                    PolyGlueRuntimeError.check(nativeWatch(subscription, wake))
                    events.receive()
                    continue
                }

                PolyGlueRuntimeError.check(event.status)

                if (event.kind == END) {
                    ended = true
                    PolyGlueRuntimeError.check(event.terminal)
                    continue
                }

                check(event.kind == ITEM)
                @Suppress("UNCHECKED_CAST")
                emit(event.item as T)
                PolyGlueRuntimeError.check(nativeRequest(subscription, 1))
            }
        } finally {
            // A collector that stops early cancels the subscription, so the producer stops offering items.
            if (!ended) {
                nativeCancel(subscription)
            }

            PolyGlueRuntimeError.check(nativeRelease(subscription))
        }
    }

    @JvmStatic
    private external fun nativeSubscribe(source: LongArray, output: LongArray): Int

    @JvmStatic
    private external fun nativeRequest(subscription: LongArray, count: Long): Int

    @JvmStatic
    private external fun nativeWatch(subscription: LongArray, signal: StreamWake): Int

    @JvmStatic
    private external fun nativeCancel(subscription: LongArray): Int

    @JvmStatic
    private external fun nativeRelease(ticket: LongArray): Int
}
