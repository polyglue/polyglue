package polyglue.example

import calculator.Answer
import calculator.Calculator
import calculator.Operands

/** Answers with the number of the activity that owns it, so a caller sees which activity it reached. */
internal class ActivityCalculator(private val activity: Long) : Calculator {
    override fun sum(input: Operands): Answer = Answer(activity, true, 0f, 0.0)

    override fun reset() = Unit
}
