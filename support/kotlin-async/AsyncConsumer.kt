package polyglue.support

import java.util.concurrent.atomic.AtomicReference
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CancellableContinuation
import kotlinx.coroutines.suspendCancellableCoroutine

internal class AsyncConsumer<T>(private val continuation: CancellableContinuation<T>, private val decode: (LongArray, Array<ByteArray?>?) -> T) {
    private var outcome: Result<T>? = null

    fun materialize(words: LongArray, bytes: Array<ByteArray?>?): Int {
        return try {
            outcome = Result.success(decode(words, bytes))
            0
        } catch (error: PolyGlueRuntimeError) {
            error.status.code
        } catch (_: OutOfMemoryError) {
            10
        } catch (_: Throwable) {
            2
        }
    }

    fun complete(status: Int) {
        val result = when (status) {
            0 -> outcome ?: Result.failure(PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor))
            14 -> Result.failure(CancellationException("Native operation cancelled"))
            else -> Result.failure(PolyGlueRuntimeError(PolyGlueStatus.of(status)))
        }

        continuation.resumeWith(result)
    }

    companion object {
        suspend fun <T> await(context: PolyGlueContext, decode: (LongArray, Array<ByteArray?>?) -> T, start: (LongArray, AsyncConsumer<T>) -> Int): T {
            val source = LongArray(4)
            val token = LongArray(4)
            val authority = AtomicReference<LongArray?>(source)
            PolyGlueRuntimeError.check(nativeCancellation(context.token, source, token))

            try {
                return suspendCancellableCoroutine { continuation ->
                    val consumer = AsyncConsumer(continuation, decode)
                    continuation.invokeOnCancellation {
                        authority.getAndSet(null)?.let { nativeReleaseSource(it, true) }
                    }

                    val status = start(token, consumer)
                    if (status != 0) {
                        consumer.complete(status)
                    }
                }
            } finally {
                authority.getAndSet(null)?.let { nativeReleaseSource(it, false) }
                nativeReleaseToken(token)
            }
        }

        @JvmStatic
        private external fun nativeCancellation(context: LongArray, source: LongArray, token: LongArray): Int

        @JvmStatic
        private external fun nativeReleaseSource(source: LongArray, cancel: Boolean)

        @JvmStatic
        private external fun nativeReleaseToken(token: LongArray)
    }
}
