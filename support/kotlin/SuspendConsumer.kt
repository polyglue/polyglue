package polyglue.support.kotlin

import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.support.AsyncConsumer
import polyglue.support.CancellationToken
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueRuntimeError

// Suspends the caller until one async call that native code runs completes. Cancelling the coroutine requests the cancellation the native operation observes, and the coroutine then ignores the late outcome.
internal object SuspendConsumer {
    suspend fun <T> await(context: PolyGlueContext, declared: CancellationToken?, decode: AsyncConsumer.Decoder<T>, start: AsyncConsumer.Starter): T = suspendCancellableCoroutine { continuation ->
        val outcome = object : AsyncConsumer.Outcome<T> {
            override fun succeed(value: T) {
                continuation.resume(value)
            }

            override fun fail(error: PolyGlueRuntimeError) {
                continuation.resumeWithException(error)
            }
        }

        val call = AsyncConsumer.start(context, declared, decode, start, outcome)
        continuation.invokeOnCancellation { call.cancel() }
    }
}
