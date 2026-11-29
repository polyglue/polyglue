import AppCalculator
import Foundation
import PolyGlueAppleFixture

@main
struct ImportedCalculatorCheck {
    static func main() throws {
        var context = pg_token()
        precondition(pg_context_open(&context) == PG_OK)
        defer {
            precondition(pg_context_close(context) == PG_OK)
            precondition(pg_context_release(context) == PG_OK)
        }

        try autoreleasepool {
            var native = pg_token()
            precondition(bind_cpp_calculator(context, &native) == PG_OK)
            let owner = try ObjcProvider(retainingNativeOwner: native)
            precondition(pg_provider_release(native) == PG_OK)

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
                precondition(error.domain == PGObjcErrorDomain && error.code == Int(PG_PROVIDER_FAILED))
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
            precondition(verify_foreign_calculator(native) == PG_OK)
            precondition(pg_provider_release(native) == PG_OK)
            try owner.close()
        }

        print("Swift imported Objective-C calculator interop passed")
    }
}
