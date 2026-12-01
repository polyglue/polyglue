import ModeBindings

@main
struct NominalCheck {
    static func main() throws {
        try verifyCppProvider()
        try verifySwiftProvider()
        print("Apple enum and flags interop passed")
    }

    static func verifyCppProvider() throws {
        try ConfigurationFixture.install()
        let api = try ServiceRegistry.get(Configuration.self)
        let response = try api.configure(input: Envelope(settings: Settings(mode: .Default, access: [.Read, .Remote])))
        precondition(response.settings.mode.rawValue == Int32.min && response.settings.access == .All)
        let empty = try api.configure(input: Envelope(settings: Settings(mode: .Current, access: .None)))
        precondition(empty.settings.access.isEmpty && Mode(rawValue: 42) == nil)

        do {
            _ = try api.configure(input: Envelope(settings: Settings(mode: .Current, access: Access(rawValue: 2))))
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
