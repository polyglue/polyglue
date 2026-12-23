package polyglue.support.kotlin

import java.util.concurrent.RejectedExecutionException
import java.util.concurrent.atomic.AtomicReference
import kotlin.coroutines.ContinuationInterceptor
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.Job
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.job
import kotlinx.coroutines.launch
import polyglue.support.AsyncProvider
import polyglue.support.PolyGlueStatus
import polyglue.support.ProviderFailure

// Runs one async operation that a Kotlin implementation provides as a suspend function in the scope given to set, and reports its outcome to native code once.
internal object CoroutineProvider {
    fun validate(scope: CoroutineScope) {
        require(scope.coroutineContext[Job] != null && scope.coroutineContext[ContinuationInterceptor] is CoroutineDispatcher)
    }

    fun <T> dispatch(scope: CoroutineScope, execution: LongArray, run: suspend () -> T, encode: (T) -> Unit, finish: AsyncProvider.Finish): Int {
        // A job that never ran, because its scope ended first, was cancelled.
        val outcome = AtomicReference<ProviderFailure?>(ProviderFailure.of(PolyGlueStatus.Cancelled))
        val job = scope.launch(start = CoroutineStart.LAZY) { outcome.set(attempt(execution, run, encode)) }

        job.invokeOnCompletion { failure ->
            val reported = if (failure?.cause is RejectedExecutionException) ProviderFailure.of(PolyGlueStatus.SchedulerRejected) else outcome.get()

            if (reported == null) {
                AsyncProvider.succeed(finish)
            } else {
                AsyncProvider.fail(finish, reported)
            }
        }

        try {
            job.start()
        } catch (failure: Throwable) {
            outcome.set(ProviderFailure.of(PolyGlueStatus.SchedulerRejected))
            job.cancel(CancellationException("Provider dispatch failed", failure))
        }

        return 0
    }

    // Returns the failure of the implementation, or null once its value is encoded. Nothing suspends after the encoding, so an encoded value always reaches native code.
    private suspend fun <T> attempt(execution: LongArray, run: suspend () -> T, encode: (T) -> Unit): ProviderFailure? {
        if (AsyncProvider.cancelled(execution)) {
            return ProviderFailure.of(PolyGlueStatus.Cancelled)
        }

        return try {
            // A caller that cancels while the coroutine runs cancels its job.
            AsyncProvider.watch(execution, CallerDeparture(currentCoroutineContext().job))
            val value = coroutineScope { run() }
            encode(value)
            null
        } catch (error: TimeoutCancellationException) {
            ProviderFailure.of(ProviderDeadline.failure(error))
        } catch (error: Throwable) {
            ProviderFailure.of(error)
        }
    }
}
