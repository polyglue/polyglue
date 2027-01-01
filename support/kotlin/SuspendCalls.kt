package polyglue.support.kotlin

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.job
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.support.AsyncOutcome
import polyglue.support.NativeCall
import polyglue.support.PolyGlueErrorDetails
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ProviderCall
import java.util.concurrent.RejectedExecutionException
import kotlin.coroutines.intrinsics.suspendCoroutineUninterceptedOrReturn
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException

/** Runs the async calls between coroutines and native code, which calls these functions. */
internal object SuspendCalls {
    private val defaultScope = CoroutineScope(SupervisorJob() + Dispatchers.Default)

    /** Suspends the caller until native code answers. Cancelling the coroutine cancels the native call. */
    @JvmStatic
    suspend fun await(call: NativeCall): Any? = suspendCancellableCoroutine { continuation ->
        continuation.invokeOnCancellation { call.cancel() }

        call.watch(
            object : AsyncOutcome {
                override fun succeed(value: Any?) = continuation.resume(value)

                override fun fail(error: PolyGlueRuntimeError) = continuation.resumeWithException(error)
            },
        )
    }

    /** Runs the suspend function of an implementation in its scope and gives its answer to native code once. */
    @JvmStatic
    fun run(call: ProviderCall, scope: Any?) {
        // A job that never ran, because its scope ended first, was cancelled.
        var outcome: Result<Any?> = Result.failure(PolyGlueRuntimeError(PolyGlueStatus.Cancelled))
        val job = ((scope as? CoroutineScope) ?: defaultScope).launch(start = CoroutineStart.LAZY) { outcome = answer(call) }

        job.invokeOnCompletion { ending ->
            if (ending?.cause is RejectedExecutionException) {
                call.fail(PolyGlueRuntimeError(PolyGlueStatus.SchedulerRejected))
            } else {
                outcome.fold(call::succeed, call::fail)
            }
        }

        try {
            job.start()
        } catch (failure: Throwable) {
            outcome = Result.failure(PolyGlueRuntimeError(PolyGlueStatus.SchedulerRejected))
            job.cancel(CancellationException("The dispatcher refused the call", failure))
        }
    }

    private suspend fun answer(call: ProviderCall): Result<Any?> {
        val job = currentCoroutineContext().job

        return try {
            call.onCancel { job.cancel() }
            Result.success(coroutineScope { suspendCoroutineUninterceptedOrReturn { continuation -> call.invoke(continuation) } })
        } catch (error: Throwable) {
            Result.failure(failure(error))
        }
    }

    /** Coroutines report an expired withTimeout as a kind of cancellation. An implementation that ran out of its own time failed with a deadline, and nobody cancelled it. */
    fun failure(error: Throwable): Throwable = if (error is TimeoutCancellationException) PolyGlueRuntimeError(PolyGlueStatus.DeadlineExceeded, PolyGlueErrorDetails("", "", error.message.orEmpty())) else error
}
