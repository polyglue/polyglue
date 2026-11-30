import AppCalculator
import Foundation
import PolyGlueAppleFixture

@main
struct ImportedCalculatorCheck {
    static func main() throws {
        var context = polyglue_token()
        precondition(polyglue_context_open(&context) == POLYGLUE_OK)
        defer {
            precondition(polyglue_context_close(context) == POLYGLUE_OK)
            precondition(polyglue_context_release(context) == POLYGLUE_OK)
        }

        try verifyServiceSlot()

        try autoreleasepool {
            var native = polyglue_token()
            precondition(bind_cpp_calculator(context, &native) == POLYGLUE_OK)
            let owner = try ObjcProvider(retainingNativeOwner: native)
            precondition(polyglue_provider_release(native) == POLYGLUE_OK)

            var error: NSError?
            let connected = connectCalculator(owner, error: &error)
            if let error {
                throw error
            }
            guard let calculator = connected else {
                preconditionFailure("Missing imported calculator")
            }

            let answer = try calculator.sum(Operands(leftValue: .max, rightValue: 23))
            precondition(answer.value == 2_147_483_670 && answer.nonnegativeRight && answer.ratio.bitPattern == 0x80000000 && answer.precision.bitPattern == 1)
            let negativeRight = try calculator.sum(Operands(leftValue: 10, rightValue: -1))
            precondition(!negativeRight.nonnegativeRight && negativeRight.ratio.isInfinite && negativeRight.precision.isNaN)
            try calculator.reset()

            do {
                _ = try calculator.sum(Operands(leftValue: -1, rightValue: 0))
                preconditionFailure("Expected provider failure")
            } catch let error as NSError {
                precondition(error.domain == PolyGlueObjcErrorDomain && error.code == Int(POLYGLUE_PROVIDER_FAILED))
            }

            let binding = bindCalculator(ImportedCalculator(), context: context, error: &error)
            if let error {
                throw error
            }
            guard let provider = binding else {
                preconditionFailure("Missing imported provider owner")
            }

            try provider.retainNativeOwner(&native)
            try provider.close()
            precondition(verify_foreign_calculator(native) == POLYGLUE_OK)
            precondition(polyglue_provider_release(native) == POLYGLUE_OK)
            try owner.close()
        }

        print("Swift imported Objective-C calculator interop passed")
    }

    // Swift sees the Objective-C service class with throwing methods and reaches the C++ calculator through it.
    private static func verifyServiceSlot() throws {
        let service = try CalculatorService.get()
        precondition(set_cpp_calculator_service() == POLYGLUE_OK)
        let present = try CalculatorService.contains()
        precondition(present)

        let answer = try service.sum(Operands(leftValue: 2, rightValue: 3))
        precondition(answer.value == 5)

        try CalculatorService.clear()
        let cleared = try !CalculatorService.contains()
        precondition(cleared)
    }
}
