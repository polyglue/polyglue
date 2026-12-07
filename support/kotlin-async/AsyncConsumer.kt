package polyglue.support

import java.util.concurrent.atomic.AtomicReference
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

    // A failed operation carries the operation, phase and message its provider published, or null parts when it published none.
    fun complete(status: Int, operation: ByteArray?, phase: ByteArray?, message: ByteArray?) {
        // A cancelled coroutine ignores this result, so a Cancelled status here comes from a declared token or the provider.
        val details = if (operation != null && phase != null && message != null) PolyGlueErrorDetails(operation.decodeToString(), phase.decodeToString(), message.decodeToString()) else null
        val result = when (status) {
            0 -> outcome ?: Result.failure(PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor))
            else -> Result.failure(PolyGlueRuntimeError(PolyGlueStatus.of(status), details))
        }

        continuation.resumeWith(result)
    }

    companion object {
        // The call observes one token: the coroutine's own source, which a declared token also requests when it is cancelled.
        suspend fun <T> await(context: PolyGlueContext, declared: CancellationToken?, decode: (LongArray, Array<ByteArray?>?) -> T, start: (LongArray, AsyncConsumer<T>) -> Int): T {
            val source = LongArray(4)
            val token = LongArray(4)
            val observer = LongArray(4)
            val authority = AtomicReference<LongArray?>(source)
            PolyGlueRuntimeError.check(nativeCancellation(context.token, source, token))

            try {
                if (declared != null) {
                    PolyGlueRuntimeError.check(nativeLink(declared.borrow(), source, observer))
                }

                return suspendCancellableCoroutine { continuation ->
                    val consumer = AsyncConsumer(continuation, decode)
                    continuation.invokeOnCancellation {
                        authority.getAndSet(null)?.let { nativeReleaseSource(it, true) }
                    }

                    val status = start(token, consumer)
                    if (status != 0) {
                        consumer.complete(status, null, null, null)
                    }
                }
            } finally {
                if (declared != null) {
                    nativeReleaseObserver(observer)
                }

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

        @JvmStatic
        private external fun nativeLink(declared: LongArray, source: LongArray, observer: LongArray): Int

        @JvmStatic
        private external fun nativeReleaseObserver(observer: LongArray)
    }
}
