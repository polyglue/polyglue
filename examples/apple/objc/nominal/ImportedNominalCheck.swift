import Foundation
import Household
import PolyGlueObjC

@main
struct ImportedNominalCheck {
    static func main() throws {
        try autoreleasepool {
            try ConfigurationFixture.setService()
            let api = try ObjcServiceRegistry.get(Configuration.self as Protocol) as! any Configuration

            let flags: Sharing = [.read, .remote]
            let result = try api.configure(Envelope(settings: Settings(availability: .default, sharing: flags)))
            precondition(result.settings.availability.rawValue == Int32.min && result.settings.sharing.rawValue == 2_147_483_649)
            var selected = Availability.default
            try api.select(.default, sharing: [], result: &selected)
            precondition(selected == .current)

            do {
                try api.invalidResult(result: &selected)
                preconditionFailure("Accepted an unknown enum result")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidDescriptor && selected == .current)
            }

            do {
                _ = try api.configure(Envelope(settings: Settings(availability: .current, sharing: Sharing(rawValue: 2))))
                preconditionFailure("Accepted an unknown flag bit")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidArgument)
            }

            try ObjcServiceRegistry.clear(Configuration.self as Protocol)
        }
        print("Swift imported Objective-C enum and flags interop passed")
    }
}
