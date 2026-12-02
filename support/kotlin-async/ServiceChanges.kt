package polyglue.support

import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.buffer
import kotlinx.coroutines.flow.callbackFlow

/** Turns the change signals of one service slot into a conflated flow. Collecting it opens an observation and emits once at once, so the collector can read the current values, and cancelling the collector closes it. */
internal object ServiceChanges {
    fun flow(subscribe: (PolyGlueServiceObserver, LongArray) -> Int): Flow<Unit> = callbackFlow {
        PolyGlueBinary.load()
        val observation = LongArray(4)
        PolyGlueRuntimeError.check(subscribe(PolyGlueServiceObserver { trySend(Unit) }, observation))
        trySend(Unit)
        awaitClose { PolyGlueRuntimeError.check(nativeClose(observation)) }
    }.buffer(Channel.CONFLATED)

    @JvmStatic
    private external fun nativeClose(observation: LongArray): Int
}
