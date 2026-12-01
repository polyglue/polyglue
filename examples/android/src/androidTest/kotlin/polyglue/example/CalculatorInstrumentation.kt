package polyglue.example

import android.app.Activity
import android.app.Instrumentation
import android.os.Bundle
import polyglue.generated.calculator.CalculatorBinding
import polyglue.generated.calculator.Operands
import polyglue.example.modes_bindings.Access
import polyglue.example.modes_bindings.ConfigurationBinding
import polyglue.example.modes_bindings.Envelope
import polyglue.example.modes_bindings.Mode
import polyglue.example.modes_bindings.Settings
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

public class CalculatorInstrumentation : Instrumentation() {
    override fun onCreate(arguments: Bundle?) {
        super.onCreate(arguments)
        start()
    }

    override fun onStart() {
        val result = Bundle()

        try {
            System.loadLibrary("android-fixture")
            verifyCalls()
            result.putString("stream", "\nAndroid calculator interop passed\nAndroid enum and flags interop passed\nAndroid text and bytes interop passed\nAndroid async playback passed\nAndroid async consumer passed\nAndroid business results passed\nAndroid optional values passed\nAndroid scalar arrays passed\nAndroid scalar lists passed\nAndroid service slots passed\nAndroid media player passed\n")
            finish(Activity.RESULT_OK, result)
        } catch (failure: Throwable) {
            result.putString("stream", "\n${failure.stackTraceToString()}\n")
            finish(Activity.RESULT_CANCELED, result)
        }
    }

    private fun verifyCalls() {
        val control = LongArray(4)
        check(openContext(control) == 0)

        try {
            val cpp = LongArray(4)
            check(bindCpp(control, cpp) == 0)

            try {
                PolyGlueProvider.retainingNative(cpp).use { owner ->
                    val escaped = CalculatorBinding.connect(owner) { calculator ->
                        val answer = calculator.sum(Operands(Int.MAX_VALUE, 23))
                        check(answer.value == 2_147_483_670L && answer.nonnegativeRight && answer.ratio.toRawBits() == Int.MIN_VALUE && answer.precision.toRawBits() == 1L)
                        val special = calculator.sum(Operands(10, -1))
                        check(!special.nonnegativeRight && special.ratio.isInfinite() && special.precision.isNaN())
                        checkStatus(PolyGlueStatus.ProviderFailed) { calculator.sum(Operands(-1, 0)) }
                        calculator.reset()
                        calculator
                    }
                    checkStatus(PolyGlueStatus.StaleHandle) { escaped.reset() }
                }
            } finally {
                check(releaseOnCppThread(cpp) == 0)
            }

            val context = PolyGlueContext.borrowingNative(control)
            verifyNominalCalls(control, context)
            ValueChecks.verify(control, context)
            AudioChecks.verify(this, context)
            AsyncChecks.verify(control, context)
            ResultChecks.verify(control, context)
            OptionalChecks.verify(control, context)
            ArrayChecks.verify(control, context)
            RegistryChecks.verify(this)
            PlayerChecks.verify(this)
            val provider = KotlinCalculator(Thread.currentThread())
            val native = CalculatorBinding.bind(provider, context).use { it.retainNativeOwner() }

            try {
                check(verifyKotlin(native) == 0)
                check(closeContext(control) == 11)
                checkStatus(PolyGlueStatus.ClosedContext) { CalculatorBinding.bind(provider, context) }
            } finally {
                check(releaseOnCppThread(native) == 0)
            }

            check(verifyKotlin(native) == 4)
        } finally {
            PolyGlueProvider.drainDeferredReleases()
            check(closeContext(control) == 0)
            check(releaseContext(control) == 0)
        }
    }

    private fun verifyNominalCalls(control: LongArray, context: PolyGlueContext) {
        val cpp = LongArray(4)
        check(bindCppConfiguration(control, cpp) == 0)

        try {
            PolyGlueProvider.retainingNative(cpp).use { owner ->
                ConfigurationBinding.connect(owner) { configuration ->
                    val access = Access.Read or Access.Remote
                    check(access.rawValue == 2_147_483_649u && access == Access.All)
                    check((access and Access.Remote) == Access.Remote && (access xor Access.Read) == Access.Remote && Access.Read.inv() == Access.Remote)
                    val settings = Settings(Mode.Default, access)
                    check(configuration.configure(Envelope(settings)).settings == settings)
                    check(Mode.fromRawValue(Int.MIN_VALUE) == Mode.Default)
                    check(configuration.configure(Envelope(Settings(Mode.Current, Access.None))).settings.access.rawValue == 0u)
                    checkStatus(PolyGlueStatus.InvalidArgument) { Mode.fromRawValue(42) }
                    checkStatus(PolyGlueStatus.InvalidArgument) { Access.fromBits(2u) }
                    checkStatus(PolyGlueStatus.InvalidDescriptor) { configuration.invalidResult() }
                }
            }
            check(verifyRejectedNominalWords(cpp) == 0)
        } finally {
            check(releaseOnCppThread(cpp) == 0)
        }

        val retained = ConfigurationBinding.bind(KotlinConfiguration(), context).use { it.retainNativeOwner() }

        try {
            check(verifyKotlinConfiguration(retained) == 0)
        } finally {
            check(releaseOnCppThread(retained) == 0)
        }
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

    private external fun openContext(output: LongArray): Int
    private external fun closeContext(context: LongArray): Int
    private external fun releaseContext(context: LongArray): Int
    private external fun bindCpp(context: LongArray, output: LongArray): Int
    private external fun bindCppConfiguration(context: LongArray, output: LongArray): Int
    private external fun verifyKotlin(owner: LongArray): Int
    private external fun verifyKotlinConfiguration(owner: LongArray): Int
    private external fun verifyRejectedNominalWords(owner: LongArray): Int
    private external fun releaseOnCppThread(owner: LongArray): Int
}
