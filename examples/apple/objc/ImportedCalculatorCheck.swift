import AppCalculator
import Foundation
import PolyGlueAppleFixture

@main
struct ImportedCalculatorCheck {
    static func main() throws {
        try verifyServiceSlot()
        try verifyCppProvider()
        try verifySwiftProvider()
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

    private static func verifyCppProvider() throws {
        precondition(set_cpp_calculator_service() == POLYGLUE_OK)
        let calculator = try CalculatorService.get()

        let answer = try calculator.sum(Operands(leftValue: .max, rightValue: 23))
        precondition(answer.value == 2_147_483_670 && answer.nonnegativeRight && answer.ratio.bitPattern == 0x80000000 && answer.precision.bitPattern == 1)
        let negativeRight = try calculator.sum(Operands(leftValue: 10, rightValue: -1))
        precondition(!negativeRight.nonnegativeRight && negativeRight.ratio.isInfinite && negativeRight.precision.isNaN)
        try calculator.reset()

        do {
            _ = try calculator.sum(Operands(leftValue: -1, rightValue: 0))
            preconditionFailure("Expected provider failure")
        } catch let error as ObjcStatus {
            precondition(error.code == .providerFailed)
        }

        try CalculatorService.clear()
    }

    private static func verifySwiftProvider() throws {
        try CalculatorService.set(ImportedCalculator())
        precondition(verify_calculator_service() == POLYGLUE_OK)
        try CalculatorService.clear()
    }
}
