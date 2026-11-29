package polyglue.example

import polyglue.generated.calculator.Answer
import polyglue.generated.calculator.Calculator
import polyglue.generated.calculator.Operands

internal class KotlinCalculator(private val registrationThread: Thread) : Calculator {
    override fun sum(input: Operands): Answer {
        check(Thread.currentThread() !== registrationThread)
        require(input.leftValue >= 0)
        return Answer(input.leftValue.toLong() + input.rightValue, input.rightValue >= 0)
    }

    override fun reset() {
        check(Thread.currentThread() !== registrationThread)
    }
}
