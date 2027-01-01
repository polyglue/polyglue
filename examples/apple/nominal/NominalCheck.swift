import Household
import PolyGlue

@main
struct NominalCheck {
    static func main() throws {
        try verifyCppProvider()
        try verifySwiftProvider()
        print("Apple enum and flags interop passed")
    }

    static func verifyCppProvider() throws {
        try ConfigurationFixture.setService()
        let api = try ServiceRegistry.get(Configuration.self)
        let response = try api.configure(input: Envelope(settings: Settings(availability: .default, sharing: [.read, .remote])))
        precondition(response.settings.availability.rawValue == Int32.min && response.settings.sharing == .all)
        let empty = try api.configure(input: Envelope(settings: Settings(availability: .current, sharing: .none)))
        precondition(empty.settings.sharing.isEmpty && Availability(rawValue: 42) == nil)

        do {
            _ = try api.configure(input: Envelope(settings: Settings(availability: .current, sharing: Sharing(rawValue: 2))))
            preconditionFailure("Native call accepted an unknown flag bit")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidArgument)
        }

        do {
            _ = try api.invalidResult()
            preconditionFailure("Native call returned an unknown enum value")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidDescriptor)
        }
    }

    static func verifySwiftProvider() throws {
        try ServiceRegistry.set(Configuration.self, SwiftConfiguration())
        let api = try ServiceRegistry.get(Configuration.self)

        do {
            _ = try api.invalidFlags()
            preconditionFailure("Swift provider returned an unknown flag bit")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidDescriptor)
        }

        try ConfigurationFixture.verify()
        try ServiceRegistry.clear(Configuration.self)
    }
}
