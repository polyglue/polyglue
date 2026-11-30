import CalculatorBindings
import Darwin
import PolyGlueNativeABI


final class SwiftCalculator: Calculator, Sendable {
    func sum(input: Operands) throws -> Answer {
        precondition(pthread_main_np() == 0)

        guard input.leftValue >= 0 else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }

        let nonnegative = input.rightValue >= 0
        return Answer(value: Int64(input.leftValue) + Int64(input.rightValue), nonnegativeRight: nonnegative, ratio: nonnegative ? -0.0 : .infinity, precision: nonnegative ? .leastNonzeroMagnitude : .nan)
    }

    func reset() {
        precondition(pthread_main_np() == 0)
    }
}
