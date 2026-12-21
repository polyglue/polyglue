package polyglue.support.kotlin

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.launch
import kotlin.coroutines.ContinuationInterceptor
import java.util.concurrent.RejectedExecutionException
import java.util.concurrent.atomic.AtomicInteger
import polyglue.support.AsyncProvider
import polyglue.support.PolyGlueRuntimeError

// Runs one async operation that a Kotlin implementation provides as a suspend function in the scope given to set, and reports its outcome to native code once.
internal object CoroutineProvider {
    fun validate(scope: CoroutineScope) {
        require(scope.coroutineContext[Job] != null && scope.coroutineContext[ContinuationInterceptor] is CoroutineDispatcher)
    }

    fun dispatch(scope: CoroutineScope, execution: LongArray, output: LongArray, outputBytes: Array<ByteArray?>?, run: suspend () -> Unit, finish: (Int, LongArray, Array<ByteArray?>?) -> Unit): Int {
        val outcome = AtomicInteger(14)
        val job = scope.launch(start = CoroutineStart.LAZY) {
            val status = try {
                if (AsyncProvider.cancelled(execution)) {
                    14
                } else {
                    coroutineScope { run() }
                    0
                }
            } catch (error: PolyGlueRuntimeError) {
                error.status.code
            } catch (_: CancellationException) {
                14
            } catch (_: OutOfMemoryError) {
                10
            } catch (_: Throwable) {
                13
            }
            outcome.set(status)
        }
        job.invokeOnCompletion { failure ->
            val status = when {
                failure?.cause is RejectedExecutionException -> 17
                failure is CancellationException && outcome.get() == 0 -> 14
                else -> outcome.get()
            }
            finish(status, output, outputBytes)
        }
        try {
            job.start()
        } catch (failure: Throwable) {
            outcome.set(17)
            job.cancel(CancellationException("Provider dispatch failed", failure))
        }
        return 0
    }
}
