import Calculator
import Foundation
import Darwin

final class ImportedCalculator: NSObject, Calculator {
    private let registrationThread = pthread_self()

    func sum(_ input: Operands) throws -> Answer {
        precondition(pthread_equal(registrationThread, pthread_self()) == 0)

        if input.leftValue < 0 {
            throw NSError(domain: PGObjcErrorDomain, code: Int(PG_PROVIDER_FAILED))
        }

        return Answer(value: Int64(input.leftValue) + Int64(input.rightValue), nonnegativeRight: input.rightValue >= 0)
    }

    func reset() throws {
        precondition(pthread_equal(registrationThread, pthread_self()) == 0)
    }
}
