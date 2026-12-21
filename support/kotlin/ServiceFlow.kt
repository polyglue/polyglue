package polyglue.support.kotlin

import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.buffer
import kotlinx.coroutines.flow.callbackFlow
import polyglue.support.ServiceChanges

/** Turns the change signals of one service slot into a conflated flow. Collecting it opens an observation and emits once at once, so the collector can read the current values, and cancelling the collector closes it. */
internal object ServiceFlow {
    fun flow(subscribe: ServiceChanges.Subscribe): Flow<Unit> = callbackFlow {
        val changes = ServiceChanges.open({ trySend(Unit) }, subscribe)
        awaitClose { changes.close() }
    }.buffer(Channel.CONFLATED)
}
