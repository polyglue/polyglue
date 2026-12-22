package polyglue.example

import polyglue.example.meter.Meter
import polyglue.example.meter.Progress
import polyglue.example.meter.Watcher
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.kotlin.ServiceRegistry

// A Kotlin watcher that calls the C++ closures it receives: one during its call, a retained one until it drops it, and a scoped one after its call ended.
internal class KotlinWatcher : Watcher {
    private var held: Progress? = null
    private var expired: Progress? = null

    override fun observe(size: Long, progress: Progress): Long {
        var done = 0L

        while (done < size && progress(done + 1, size)) {
            done++
        }

        expired = progress
        return done
    }

    override fun hold(progress: Progress) {
        held = progress
    }

    override fun poke(done: Long): Boolean = held?.invoke(done, done) ?: false

    // Dropping the retained closure is enough. The collector releases its native reference later.
    override fun drop() {
        held = null
    }

    override fun stale(): Int = try {
        expired?.invoke(1, 1)
        0
    } catch (error: PolyGlueRuntimeError) {
        error.status.code
    }
}

internal object MeterChecks {
    fun verify() {
        verifyClosures()
        verifyCollection()
    }

    // Kotlin passes scoped, retained and one-shot closures to C++. The retained closure's global reference is released once C++ forgets it.
    private fun verifyClosures() {
        val meter = Meter.create()
        var calls = 0
        check(meter.run(5) { done, total -> ++calls < 3 && done <= total } == 2L && calls == 3)
        check(meter.run(3) { _, _ -> meter.run(2) { _, _ -> true } == 2L } == 3L) { "A Kotlin lambda calls C++ again with a lambda of its own" }

        val baseline = nativeGlobalReferences()
        var fired = 0L
        meter.keep { done, _ ->
            fired += done
            true
        }
        check(nativeGlobalReferences() == baseline + 1)
        check(meter.fire(7) && fired == 7L)
        meter.forget()
        ServiceRegistry.drainDeferredReleases()
        check(nativeGlobalReferences() == baseline)

        check(meter.once({ value -> "$value!" }, "go") == "go!")
    }

    // The collector releases a retained C++ closure that the Kotlin watcher dropped.
    private fun verifyCollection() {
        val meter = Meter.create()
        check(meter.drive(KotlinWatcher()) == 3407L)
        awaitCollected("Collecting a dropped retained closure releases the C++ closure") { meter.released() }
    }

    // The collector runs when the runtime decides, so the check asks for it until the condition holds or the time runs out.
    private fun awaitCollected(message: String, condition: () -> Boolean) {
        val deadline = System.nanoTime() + 10_000_000_000L

        while (!condition()) {
            check(System.nanoTime() < deadline) { message }
            Runtime.getRuntime().gc()
            Thread.sleep(10)
        }
    }

    private external fun nativeGlobalReferences(): Long
}
