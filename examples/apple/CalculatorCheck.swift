import CalculatorBindings
import PolyGlueAppleFixture
import PolyGlueNativeABI

@main
struct CalculatorCheck {
    static func main() throws {
        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        try verifyNativeProvider(context: context)
        try verifySwiftProvider(context: context)
        try check(polyglue_context_close(context))
        try verifyRejectedBinding(context: context)
        try check(polyglue_context_release(context))
        print("Apple calculator interop passed")
    }

    static func verifyNativeProvider(context: polyglue_token) throws {
        var token = polyglue_token()
        try check(bind_cpp_calculator(context, &token))
        let owner = try PolyGlueProvider(retaining: token)
        try check(polyglue_provider_release(token))

        let calculator = try connect(Calculator.self, using: owner)
        try owner.close()
        let answer = try calculator.sum(input: Operands(leftValue: Int32.max, rightValue: 23))
        precondition(answer.value == 2_147_483_670 && answer.nonnegativeRight && answer.ratio.bitPattern == 0x80000000 && answer.precision.bitPattern == 1)
        let negativeRight = try calculator.sum(input: Operands(leftValue: 10, rightValue: -1))
        precondition(!negativeRight.nonnegativeRight && negativeRight.ratio.isInfinite && negativeRight.precision.isNaN)
        try calculator.reset()

        do {
            _ = try calculator.sum(input: Operands(leftValue: -1, rightValue: 0))
            preconditionFailure("Native provider accepted an invalid input")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_PROVIDER_FAILED)
        }

        do {
            _ = try connect(Calculator.self, using: owner)
            preconditionFailure("Connection accepted a closed owner")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_STALE_HANDLE)
        }
    }

    static func verifySwiftProvider(context: polyglue_token) throws {
        weak var observed: SwiftCalculator?
        let owner: PolyGlueProvider

        do {
            let implementation = SwiftCalculator()
            observed = implementation
            owner = try bind(implementation, in: context)
        }

        precondition(observed != nil)

        let token = try owner.retainNativeOwner()
        try owner.close()
        try check(verify_foreign_calculator(token))
        precondition(observed != nil)
        try check(polyglue_provider_release(token))
        precondition(observed == nil)
    }

    static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }

    static func verifyRejectedBinding(context: polyglue_token) throws {
        weak var observed: SwiftCalculator?

        do {
            let implementation = SwiftCalculator()
            observed = implementation

            do {
                _ = try bind(implementation, in: context)
                preconditionFailure("Binding accepted a closed context")
            } catch let error as PolyGlueRuntimeError {
                precondition(error.status == POLYGLUE_CLOSED_CONTEXT)
            }
        }

        precondition(observed == nil)
    }
}
