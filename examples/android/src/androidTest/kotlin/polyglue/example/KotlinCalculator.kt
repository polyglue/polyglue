package polyglue.example

import polyglue.generated.calculator.Answer
import polyglue.generated.calculator.Calculator
import polyglue.generated.calculator.Operands

internal class KotlinCalculator(private val registrationThread: Thread) : Calculator {
    override fun sum(input: Operands): Answer {
        check(Thread.currentThread() !== registrationThread)
        require(input.leftValue >= 0)
        val nonnegative = input.rightValue >= 0
        val ratio = if (nonnegative) -0.0f else Float.POSITIVE_INFINITY
        val precision = if (nonnegative) Double.MIN_VALUE else Double.NaN
        return Answer(input.leftValue.toLong() + input.rightValue, nonnegative, ratio, precision)
    }

    override fun reset() {
        check(Thread.currentThread() !== registrationThread)
    }
}
