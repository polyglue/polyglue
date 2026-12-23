package polyglue.support.kotlin

import kotlinx.coroutines.Job

// Native code calls signal() once, from any thread, when the caller of a running operation cancels it, or when the reader of a stream cancels it or drops it unread. The job that works for them stops.
internal class CallerDeparture(private val job: Job) {
    fun signal() {
        job.cancel()
    }
}
