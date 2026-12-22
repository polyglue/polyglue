package polyglue.example

import android.app.Activity
import android.os.Bundle
import calculator.Calculator
import calculator.clear
import calculator.set
import java.util.concurrent.atomic.AtomicLong
import polyglue.support.kotlin.ServiceRegistry

/** Offers a calculator of its own while it lives. Android destroys and creates it again on a configuration change, and only its own service goes with it. */
public class CalculatorActivity : Activity() {
    public val number: Long = created.incrementAndGet()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        ServiceRegistry.set(Calculator::class, ActivityCalculator(number))
    }

    override fun onDestroy() {
        ServiceRegistry.clear(Calculator::class)
        super.onDestroy()
    }

    private companion object {
        private val created = AtomicLong()
    }
}
