import CalculatorBindings
import PolyGlueAppleFixture
import PolyGlueNativeABI

@main
struct CalculatorCheck {
    static func main() throws {
        try verifyNativeProvider()
        try verifySwiftProvider()
        print("Apple calculator interop passed")
    }

    static func verifyNativeProvider() throws {
        try check(set_cpp_calculator_service())

        let calculator = try ServiceRegistry.get(Calculator.self)
        let answer = try calculator.sum(input: Operands(leftValue: Int32.max, rightValue: 23))
        precondition(answer.value == 2_147_483_670 && answer.nonnegativeRight && answer.ratio.bitPattern == 0x80000000 && answer.precision.bitPattern == 1)
        let negativeRight = try calculator.sum(input: Operands(leftValue: 10, rightValue: -1))
        precondition(!negativeRight.nonnegativeRight && negativeRight.ratio.isInfinite && negativeRight.precision.isNaN)
        try calculator.reset()

        do {
            _ = try calculator.sum(input: Operands(leftValue: -1, rightValue: 0))
            preconditionFailure("Native provider accepted an invalid input")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed)
        }

        try ServiceRegistry.clear(Calculator.self)

        do {
            try calculator.reset()
            preconditionFailure("An empty calculator slot accepted a call")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .missingService)
        }
    }

    static func verifySwiftProvider() throws {
        weak var observed: SwiftCalculator?

        do {
            let implementation = SwiftCalculator()
            observed = implementation
            try ServiceRegistry.set(Calculator.self, implementation)
        }

        precondition(observed != nil)

        try check(verify_calculator_service())
        precondition(observed != nil)
        try ServiceRegistry.clear(Calculator.self)
        precondition(observed == nil)
    }

    static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
