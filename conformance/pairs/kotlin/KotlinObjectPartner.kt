package conformance.pairs.kotlin

import polyglue.support.PolyGlueRuntimeError
import java.util.concurrent.CompletableFuture
import kotlin.concurrent.thread

/** The partner that Kotlin implements for interface references and callbacks. */
internal class KotlinObjectPartner : ObjectPartner {
    private var keptStep: Step? = null
    private var lateStep: Step? = null

    override fun createCounter(label: String, start: Int): Counter = KotlinCounter(label, start)

    override fun createNamed(label: String, owner: String): NamedCounter = KotlinNamedCounter(label, owner)

    override fun echoCounter(counter: Counter): Counter = counter

    override fun echoNamed(counter: NamedCounter): Counter = counter

    override fun useCounter(counter: Counter, amount: Int): String = "${counter.label()}:${counter.add(amount)}"

    override fun useNamed(counter: NamedCounter, amount: Int): String = "${counter.label()}:${counter.owner()}:${counter.add(amount)}"

    override fun callScoped(step: Step): Int {
        lateStep = step
        return step(1) + step(2) + step(3)
    }

    override fun refusesLateStep(): Boolean = refuses(checkNotNull(lateStep))

    override fun keep(step: Step) {
        keptStep = step
    }

    override fun callKept(value: Int): Int = checkNotNull(keptStep)(value)

    override fun forget() {
        keptStep = null
    }

    override fun callOnce(step: Step, value: Int): Boolean {
        step(value)
        return refuses(step)
    }

    override fun callFromThread(step: Step, value: Int): Int {
        val answer = CompletableFuture<Int>()
        thread { runCatching { step(value) }.fold(answer::complete, answer::completeExceptionally) }
        return answer.join()
    }

    override fun createStep(amount: Int): Step = { it + amount }

    private fun refuses(step: Step): Boolean {
        try {
            step(1)
        } catch (_: PolyGlueRuntimeError) {
            return true
        }

        return false
    }
}
