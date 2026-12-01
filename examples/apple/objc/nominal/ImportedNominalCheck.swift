import Foundation
import Modes
import PolyGlueNominalFixture

@main
struct ImportedNominalCheck {
    static func main() throws {
        try autoreleasepool {
            precondition(set_cpp_configuration_service() == POLYGLUE_OK)
            let api = try ConfigurationService.get()

            let flags: Access = [.Read, .Remote]
            let result = try api.configure(Envelope(settings: Settings(mode: .Default, access: flags)))
            precondition(result.settings.mode.rawValue == Int32.min && result.settings.access.rawValue == 2_147_483_649)
            var selected = Mode.Default
            try api.select(.Default, access: [], result: &selected)
            precondition(selected == .Current)

            do {
                try api.invalidResult(result: &selected)
                preconditionFailure("Accepted an unknown enum result")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidDescriptor && selected == .Current)
            }

            do {
                _ = try api.configure(Envelope(settings: Settings(mode: .Current, access: Access(rawValue: 2))))
                preconditionFailure("Accepted an unknown flag bit")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidArgument)
            }

            try ConfigurationService.clear()
        }
        print("Swift imported Objective-C enum and flags interop passed")
    }
}
