import AppCalculator
import Foundation
import PolyGlueObjC

@main
struct ImportedCalculatorCheck {
    static func main() throws {
        try verifyServiceSlot()
        try verifyCppProvider()
        try verifySwiftProvider()
        print("Swift imported Objective-C calculator interop passed")
    }

    // Swift reaches the C++ calculator through the service registry, whose methods throw.
    private static func verifyServiceSlot() throws {
        let service = try ObjcServiceRegistry.get(Calculator.self as Protocol) as! any Calculator
        try CalculatorFixture.setService()
        let present = try ObjcServiceRegistry.contains(Calculator.self as Protocol)
        precondition(present)

        let answer = try service.sum(Operands(leftValue: 2, rightValue: 3))
        precondition(answer.value == 5)

        try ObjcServiceRegistry.clear(Calculator.self as Protocol)
        let cleared = try !ObjcServiceRegistry.contains(Calculator.self as Protocol)
        precondition(cleared)
    }

    private static func verifyCppProvider() throws {
        try CalculatorFixture.setService()
        let calculator = try ObjcServiceRegistry.get(Calculator.self as Protocol) as! any Calculator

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

        try ObjcServiceRegistry.clear(Calculator.self as Protocol)
    }

    private static func verifySwiftProvider() throws {
        try ObjcServiceRegistry.set(Calculator.self as Protocol, object: ImportedCalculator())
        try CalculatorFixture.verify()
        try ObjcServiceRegistry.clear(Calculator.self as Protocol)
    }
}
