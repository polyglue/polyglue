package polyglue.support.kotlin

import kotlinx.coroutines.TimeoutCancellationException
import polyglue.support.PolyGlueErrorDetails
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

// Coroutines report an expired withTimeout as a kind of cancellation. An implementation that ran out of its own time failed with a deadline, and nobody cancelled it.
internal object ProviderDeadline {
    fun failure(error: TimeoutCancellationException): PolyGlueRuntimeError = PolyGlueRuntimeError(PolyGlueStatus.DeadlineExceeded, PolyGlueErrorDetails("", "", error.message.orEmpty()))
}
