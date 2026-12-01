package polyglue.support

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

internal object AsyncProvider {
    fun validate(scope: CoroutineScope) {
        require(scope.coroutineContext[Job] != null && scope.coroutineContext[ContinuationInterceptor] is CoroutineDispatcher)
    }

    fun dispatch(scope: CoroutineScope, execution: LongArray, output: LongArray, outputBytes: Array<ByteArray?>?, run: suspend () -> Unit, finish: (Int, LongArray, Array<ByteArray?>?) -> Unit): Int {
        val outcome = AtomicInteger(14)
        val job = scope.launch(start = CoroutineStart.LAZY) {
            val status = try {
                if (nativeCancelled(execution)) {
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

    @JvmStatic
    private external fun nativeCancelled(execution: LongArray): Boolean
}
