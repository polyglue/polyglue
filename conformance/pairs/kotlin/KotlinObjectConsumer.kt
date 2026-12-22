package conformance.pairs.kotlin

import polyglue.support.PolyGlueStatus

/** Exchanges objects and callbacks with a partner from Kotlin and records each passed case. */
internal class KotlinObjectConsumer(private val partner: ObjectPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify() {
        verifyOwnObjects()
        verifyCreatedObjects()
        verifyInheritance()
        verifyCallbacks()
    }

    // The caller implements these counters and the partner uses them.
    private fun verifyOwnObjects() {
        val own = KotlinCounter("till", 5)
        val other = KotlinCounter("door", 50)
        requireInput(partner.useCounter(own, 2) == "till:7", "both-directions")
        requireInput(own.total == 7 && other.total == 50, "identity")
        requireRoundTrip(partner.echoCounter(own).add(3) == 10 && own.total == 10 && other.total == 50, "identity")
    }

    // The partner implements these counters and the caller uses them.
    private fun verifyCreatedObjects() {
        val first = partner.createCounter("one", 1)
        val second = partner.createCounter("two", 100)
        requireInput(first.label() == "one" && second.label() == "two", "factory")
        requireInput(first.add(1) == 2 && second.add(1) == 101 && first.add(1) == 3, "multiple-objects")
        requireRoundTrip(partner.echoCounter(first).add(1) == 4 && first.add(1) == 5, "factory")
        requireRoundTrip(partner.echoCounter(second).add(1) == 102 && first.add(1) == 6, "multiple-objects")
        requireRoundTrip(partner.useCounter(first, 4) == "one:10" && first.add(1) == 11, "both-directions")
    }

    // A derived counter returns as its base, and a cast finds the derived interface again.
    private fun verifyInheritance() {
        val own = KotlinNamedCounter("desk", "Ana")
        requireInput(partner.useNamed(own, 4) == "desk:Ana:4" && own.add(1) == 5, "inheritance")
        val created = partner.createNamed("safe", "Bia")
        val echoed = partner.echoNamed(created)
        val named = NamedCounter.cast(echoed)
        val plain = NamedCounter.cast(partner.createCounter("one", 1))
        requireRoundTrip(echoed.add(6) == 6 && created.add(1) == 7 && named?.owner() == "Bia" && plain == null, "inheritance")
    }

    private fun verifyCallbacks() {
        var calls = 0
        var thread: Thread? = null
        val step: Step = { value ->
            ++calls
            thread = Thread.currentThread()
            value + 10
        }
        requireCallback(partner.callScoped(step) == 36 && calls == 3 && partner.refusesLateStep() && calls == 3, "scoped")
        partner.keep(step)
        val kept = partner.callKept(7) == 17 && calls == 4
        partner.forget()
        requireCallback(kept && recorder.failure { partner.callKept(7) } != PolyGlueStatus.Ok && calls == 4, "retained")
        requireCallback(partner.callOnce(step, 1) && calls == 5, "one-shot")
        requireCallback(partner.callFromThread(step, 8) == 18 && calls == 6 && thread != Thread.currentThread(), "thread-affinity")
        val created = partner.createStep(20)
        requireCallback(created(2) == 22 && partner.callScoped(created) == 66, "return-values")
    }

    private fun requireInput(condition: Boolean, name: String) = recorder.require(condition, "interfaces.interface.$name", "input-output")

    private fun requireRoundTrip(condition: Boolean, name: String) = recorder.require(condition, "interfaces.interface.$name", "round-trip")

    private fun requireCallback(condition: Boolean, name: String) = recorder.require(condition, "callbacks.callback.$name", "callback-and-stream")
}
