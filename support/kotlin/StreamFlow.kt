package polyglue.support.kotlin

import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.flow
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.StreamEvent
import polyglue.support.StreamSubscription

// Collects a native stream one item at a time: each item is requested only after the previous one reached the collector, and the collector suspends until the stream signals an event.
internal object StreamFlow {
    // The flow owns the source until a collector subscribes, so the garbage collector releases the source of a flow that is dropped without being collected. Subscribing consumes the source, so a flow is collected once and a second collection fails with a stale handle.
    internal fun <T> flow(source: LongArray, take: StreamSubscription.Take<T?>): Flow<T> {
        val owner = StreamSubscription.Source(source)
        return collect(owner, take)
    }

    private fun <T> collect(owner: StreamSubscription.Source, take: StreamSubscription.Take<T?>): Flow<T> = flow {
        val subscription = LongArray(4)
        PolyGlueRuntimeError.check(owner.subscribe(subscription))
        val events = Channel<Unit>(Channel.CONFLATED)
        val wake = StreamWake(events)
        var ended = false

        try {
            PolyGlueRuntimeError.check(StreamSubscription.request(subscription, 1))

            while (!ended) {
                val event = take.take(subscription)

                if (event.status == PolyGlueStatus.NotReady.code) {
                    PolyGlueRuntimeError.check(StreamSubscription.watch(subscription, wake))
                    events.receive()
                    continue
                }

                PolyGlueRuntimeError.check(event.status)

                if (event.kind == StreamEvent.END) {
                    ended = true
                    PolyGlueRuntimeError.check(event.terminal)
                    continue
                }

                check(event.kind == StreamEvent.ITEM)
                // Generated code decodes an item only for an item event, so its value has the stream element type.
                @Suppress("UNCHECKED_CAST")
                emit(event.item as T)
                PolyGlueRuntimeError.check(StreamSubscription.request(subscription, 1))
            }
        } finally {
            // A collector that stops early cancels the subscription, so the producer stops offering items.
            if (!ended) {
                StreamSubscription.cancel(subscription)
            }

            PolyGlueRuntimeError.check(StreamSubscription.release(subscription))
        }
    }
}
