import CalculatorBindings
import Darwin
import PolyGlueNativeABI


final class SwiftCalculator: Calculator, Sendable {
    func sum(input: Operands) throws -> Answer {
        precondition(pthread_main_np() == 0)

        guard input.leftValue >= 0 else {
            throw PolyGlueRuntimeError(status: PG_PROVIDER_FAILED)
        }

        return Answer(value: Int64(input.leftValue) + Int64(input.rightValue), nonnegativeRight: input.rightValue >= 0)
    }

    func reset() {
        precondition(pthread_main_np() == 0)
    }
}
