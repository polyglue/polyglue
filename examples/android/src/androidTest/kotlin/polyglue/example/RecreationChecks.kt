package polyglue.example

import android.app.Instrumentation
import android.content.Intent
import calculator.Calculator
import calculator.Operands
import calculator.get
import polyglue.example.household.Configuration
import polyglue.example.household.clear
import polyglue.example.household.contains
import polyglue.example.household.set
import polyglue.support.kotlin.ServiceRegistry

// Android recreates an activity while the process, the JVM and its attachment live on. The activity replaces its own service, and everything the app owns stays.
internal object RecreationChecks {
    fun verify(instrumentation: Instrumentation) {
        ServiceRegistry.set(Configuration::class, KotlinConfiguration())
        val intent = Intent(instrumentation.targetContext, CalculatorActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        val first = instrumentation.startActivitySync(intent) as CalculatorActivity
        val calculator = ServiceRegistry.get(Calculator::class)
        check(answer(calculator) == first.number) { "The service answers from the first activity" }

        val monitor = instrumentation.addMonitor(CalculatorActivity::class.java.name, null, false)
        instrumentation.runOnMainSync { first.recreate() }
        val second = instrumentation.waitForMonitorWithTimeout(monitor, 30_000) as? CalculatorActivity
        instrumentation.removeMonitor(monitor)
        instrumentation.waitForIdleSync()

        check(second != null && second.number == first.number + 1 && first.isDestroyed) { "Android recreated the activity" }
        check(answer(calculator) == second.number) { "The reference taken before the recreation reaches the new activity" }
        check(ServiceRegistry.contains(Configuration::class)) { "The service of the app outlives the activity" }

        instrumentation.runOnMainSync { second.finish() }
        ServiceRegistry.clear(Configuration::class)
    }

    private fun answer(calculator: Calculator): Long = calculator.sum(Operands(1, 1)).value
}
