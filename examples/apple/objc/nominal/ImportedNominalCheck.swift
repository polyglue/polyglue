import Foundation
import Modes
import PolyGlueNominalFixture

@main
struct ImportedNominalCheck {
    static func main() throws {
        var context = polyglue_token()
        precondition(polyglue_context_open(&context) == POLYGLUE_OK)
        try autoreleasepool {
            var token = polyglue_token()
            precondition(bind_cpp_configuration(context, &token) == POLYGLUE_OK)
            let owner = try ObjcProvider(retainingNativeOwner: token)
            precondition(polyglue_provider_release(token) == POLYGLUE_OK)

            var error: NSError?
            guard let api = connectConfiguration(owner, error: &error) else {
                preconditionFailure("Missing imported configuration")
            }

            let flags: Access = [.Read, .Remote]
            let result = try api.configure(Envelope(settings: Settings(mode: .Default, access: flags)))
            precondition(result.settings.mode.rawValue == Int32.min && result.settings.access.rawValue == 2_147_483_649)
            var selected = Mode.Default
            try api.select(.Default, access: [], result: &selected)
            precondition(selected == .Current)

            do {
                try api.invalidResult(result: &selected)
                preconditionFailure("Accepted an unknown enum result")
            } catch let error as NSError {
                precondition(error.domain == PolyGlueObjcErrorDomain && error.code == Int(POLYGLUE_INVALID_DESCRIPTOR) && selected == .Current)
            }

            do {
                _ = try api.configure(Envelope(settings: Settings(mode: .Current, access: Access(rawValue: 2))))
                preconditionFailure("Accepted an unknown flag bit")
            } catch let error as NSError {
                precondition(error.domain == PolyGlueObjcErrorDomain && error.code == Int(POLYGLUE_INVALID_ARGUMENT))
            }

            try owner.close()
        }
        precondition(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK)
        print("Swift imported Objective-C enum and flags interop passed")
    }
}
