import Foundation
import Household

@main
struct ImportedNominalCheck {
    static func main() throws {
        try autoreleasepool {
            try ConfigurationFixture.setService()
            let api = try ConfigurationService.get()

            let flags: Sharing = [.Read, .Remote]
            let result = try api.configure(Envelope(settings: Settings(availability: .Default, sharing: flags)))
            precondition(result.settings.availability.rawValue == Int32.min && result.settings.sharing.rawValue == 2_147_483_649)
            var selected = Availability.Default
            try api.select(.Default, sharing: [], result: &selected)
            precondition(selected == .Current)

            do {
                try api.invalidResult(result: &selected)
                preconditionFailure("Accepted an unknown enum result")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidDescriptor && selected == .Current)
            }

            do {
                _ = try api.configure(Envelope(settings: Settings(availability: .Current, sharing: Sharing(rawValue: 2))))
                preconditionFailure("Accepted an unknown flag bit")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidArgument)
            }

            try ConfigurationService.clear()
        }
        print("Swift imported Objective-C enum and flags interop passed")
    }
}
