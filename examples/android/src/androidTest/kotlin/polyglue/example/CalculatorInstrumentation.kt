package polyglue.example

import android.app.Activity
import android.app.Instrumentation
import android.os.Bundle
import calculator.Calculator
import calculator.clear
import calculator.get
import calculator.set
import calculator.Operands
import polyglue.example.household.Availability
import polyglue.example.household.Configuration
import polyglue.example.household.Envelope
import polyglue.example.household.Settings
import polyglue.example.household.Sharing
import polyglue.example.household.clear
import polyglue.example.household.get
import polyglue.example.household.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueBinary
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

public class CalculatorInstrumentation : Instrumentation() {
    override fun onCreate(arguments: Bundle?) {
        super.onCreate(arguments)
        start()
    }

    override fun onStart() {
        val result = Bundle()

        try {
            // The checks call fixture functions of their own in the app binary before their first PolyGlue call, so they open it first.
            PolyGlueBinary.load()
            verifyCalls()
            result.putString("stream", "\nAndroid calculator interop passed\nAndroid enum and flags interop passed\nAndroid text and bytes interop passed\nAndroid async playback passed\nAndroid async consumer passed\nAndroid business results passed\nAndroid optional values passed\nAndroid scalar arrays passed\nAndroid scalar lists passed\nAndroid service slots passed\nAndroid media player passed\nAndroid custom templates passed\nAndroid direct calls passed\nAndroid nested references passed\nAndroid collections passed\nAndroid variants and time passed\nAndroid sets, maps and overloads passed\nAndroid linked modules passed\nAndroid callbacks passed\nAndroid inheritance, generics, cancellation and streams passed\nAndroid Java and Kotlin bindings of one module passed\nAndroid activity recreation passed\n")
            finish(Activity.RESULT_OK, result)
        } catch (failure: Throwable) {
            result.putString("stream", "\n${failure.stackTraceToString()}\n")
            finish(Activity.RESULT_CANCELED, result)
        }
    }

    private fun verifyCalls() {
        try {
            verifyCalculator()
            verifyNominalCalls()
            ValueChecks.verify()
            AudioChecks.verify(this)
            AsyncChecks.verify()
            ResultChecks.verify()
            OptionalChecks.verify()
            ArrayChecks.verify()
            RegistryChecks.verify(this)
            PlayerChecks.verify(this)
            TemplateChecks.verify()
            GreetingsChecks.verify()
            SubscriptionsChecks.verify()
            CollectionsChecks.verify()
            ScheduleChecks.verify()
            InventoryChecks.verify()
            LinkedModulesChecks.verify()
            MeterChecks.verify()
            ShelterChecks.verify()
            PairedChecks.verify()
            RecreationChecks.verify(this)
        } finally {
            ServiceRegistry.drainDeferredReleases()
        }
    }

    private fun verifyCalculator() {
        check(setCppCalculator() == 0)

        val calculator = ServiceRegistry.get(Calculator::class)
        val answer = calculator.sum(Operands(Int.MAX_VALUE, 23))
        check(answer.value == 2_147_483_670L && answer.nonnegativeRight && answer.ratio.toRawBits() == Int.MIN_VALUE && answer.precision.toRawBits() == 1L)
        val special = calculator.sum(Operands(10, -1))
        check(!special.nonnegativeRight && special.ratio.isInfinite() && special.precision.isNaN())
        checkStatus(PolyGlueStatus.ProviderFailed) { calculator.sum(Operands(-1, 0)) }
        calculator.reset()

        // release() frees the native reference at once, a second release does nothing and a later call fails.
        calculator.release()
        calculator.release()
        checkStatus(PolyGlueStatus.StaleHandle) { calculator.reset() }

        ServiceRegistry.set(Calculator::class, KotlinCalculator(Thread.currentThread()))
        check(verifyCalculatorService() == 0)
        ServiceRegistry.clear(Calculator::class)
    }

    private fun verifyNominalCalls() {
        check(setCppConfiguration() == 0)

        val configuration = ServiceRegistry.get(Configuration::class)
        val sharing = Sharing.READ or Sharing.REMOTE
        check(sharing.rawValue == 2_147_483_649u && sharing == Sharing.ALL)
        check((sharing and Sharing.REMOTE) == Sharing.REMOTE && (sharing xor Sharing.READ) == Sharing.REMOTE && Sharing.READ.inv() == Sharing.REMOTE)
        val settings = Settings(Availability.DEFAULT, sharing)
        check(configuration.configure(Envelope(settings)).settings == settings)
        check(Availability.fromRawValue(Int.MIN_VALUE) == Availability.DEFAULT)
        check(configuration.configure(Envelope(Settings(Availability.CURRENT, Sharing.NONE))).settings.sharing.rawValue == 0u)
        checkStatus(PolyGlueStatus.InvalidArgument) { Availability.fromRawValue(42) }
        checkStatus(PolyGlueStatus.InvalidArgument) { Sharing.fromBits(2u) }
        checkStatus(PolyGlueStatus.InvalidDescriptor) { configuration.invalidResult() }

        check(verifyRejectedNominalWords() == 0)

        ServiceRegistry.set(Configuration::class, KotlinConfiguration())
        check(verifyConfigurationService() == 0)
        ServiceRegistry.clear(Configuration::class)
    }

    private fun checkStatus(expected: PolyGlueStatus, operation: () -> Unit) {
        try {
            operation()
        } catch (failure: PolyGlueRuntimeError) {
            check(failure.status == expected)
            return
        }

        error("Expected PolyGlue status $expected")
    }

    private external fun setCppCalculator(): Int
    private external fun verifyCalculatorService(): Int
    private external fun setCppConfiguration(): Int
    private external fun verifyConfigurationService(): Int
    private external fun verifyRejectedNominalWords(): Int
}
