package polyglue.example

import android.app.Activity
import android.app.Instrumentation
import android.os.Bundle
import polyglue.generated.calculator.CalculatorBinding
import polyglue.generated.calculator.Operands
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueRuntimeError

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
            result.putString("stream", "\nAndroid calculator interop passed\n")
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
                        checkStatus(13) { calculator.sum(Operands(-1, 0)) }
                        calculator.reset()
                        calculator
                    }
                    checkStatus(4) { escaped.reset() }
                }
            } finally {
                check(releaseOnCppThread(cpp) == 0)
            }

            val context = PolyGlueContext.borrowingNative(control)
            val provider = KotlinCalculator(Thread.currentThread())
            val native = CalculatorBinding.bind(provider, context).use { it.retainNativeOwner() }

            try {
                check(verifyKotlin(native) == 0)
                check(closeContext(control) == 11)
                checkStatus(8) { CalculatorBinding.bind(provider, context) }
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

    private fun checkStatus(expected: Int, operation: () -> Unit) {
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
    private external fun verifyKotlin(owner: LongArray): Int
    private external fun releaseOnCppThread(owner: LongArray): Int
}
