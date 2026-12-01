package polyglue.example

import polyglue.example.meter.Meter
import polyglue.example.meter.Progress
import polyglue.example.meter.Watcher
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.ServiceRegistry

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

    override fun drop() {
        (held as? AutoCloseable)?.close()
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
    // Kotlin passes scoped, retained and one-shot closures to C++, and C++ passes closures to a Kotlin watcher. The retained closure's global reference is released once C++ forgets it.
    fun verify() {
        Meter.create().use { meter ->
            var calls = 0
            check(meter.run(5) { done, total -> ++calls < 3 && done <= total } == 2L && calls == 3)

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
            check(meter.drive(KotlinWatcher()) == 3415L)
        }
    }

    private external fun nativeGlobalReferences(): Long
}
