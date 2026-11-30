import ModeBindings
import PolyGlueNativeABI
import PolyGlueNominalFixture

@main
struct NominalCheck {
    static func main() throws {
        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        try verifyCppProvider(context: context)
        try verifySwiftProvider(context: context)
        try check(polyglue_context_close(context))
        try check(polyglue_context_release(context))
        print("Apple enum and flags interop passed")
    }

    static func verifyCppProvider(context: polyglue_token) throws {
        var token = polyglue_token()
        try check(bind_cpp_configuration(context, &token))
        let owner = try PolyGlueProvider(retaining: token)
        try check(polyglue_provider_release(token))

        let api = try connect(Configuration.self, using: owner)
        try owner.close()
        let response = try api.configure(input: Envelope(settings: Settings(mode: .Default, access: [.Read, .Remote])))
        precondition(response.settings.mode.rawValue == Int32.min && response.settings.access == .All)
        let empty = try api.configure(input: Envelope(settings: Settings(mode: .Current, access: .None)))
        precondition(empty.settings.access.isEmpty && Mode(rawValue: 42) == nil)

        do {
            _ = try api.configure(input: Envelope(settings: Settings(mode: .Current, access: Access(rawValue: 2))))
            preconditionFailure("Native call accepted an unknown flag bit")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_INVALID_ARGUMENT)
        }

        do {
            _ = try api.invalidResult()
            preconditionFailure("Native call returned an unknown enum value")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_INVALID_DESCRIPTOR)
        }
    }

    static func verifySwiftProvider(context: polyglue_token) throws {
        let owner = try bind(SwiftConfiguration(), in: context)
        let api = try connect(Configuration.self, using: owner)

        do {
            _ = try api.invalidFlags()
            preconditionFailure("Swift provider returned an unknown flag bit")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_INVALID_DESCRIPTOR)
        }

        let token = try owner.retainNativeOwner()
        try owner.close()
        try check(verify_foreign_configuration(token))
        try check(polyglue_provider_release(token))
    }

    static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
