import AppCalculator
import Foundation
import Darwin

final class ImportedCalculator: NSObject, Calculator {
    private let registrationThread = pthread_self()

    func sum(_ input: Operands) throws -> Answer {
        precondition(pthread_equal(registrationThread, pthread_self()) == 0)

        if input.leftValue < 0 {
            throw NSError(domain: PolyGlueObjcErrorDomain, code: Int(POLYGLUE_PROVIDER_FAILED))
        }

        let nonnegative = input.rightValue >= 0
        return Answer(value: Int64(input.leftValue) + Int64(input.rightValue), nonnegativeRight: nonnegative, ratio: nonnegative ? -0.0 : .infinity, precision: nonnegative ? .leastNonzeroMagnitude : .nan)
    }

    func reset() throws {
        precondition(pthread_equal(registrationThread, pthread_self()) == 0)
    }
}
