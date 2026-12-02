import Foundation
import Messages

@main
struct ImportedValuesCheck {
    static func main() throws {
        try autoreleasepool {
            try StoreFixture.setService()
            let api = try StoreService.get()

            let text = "\u{FEFF}e\u{0301}\u{0000}\u{1F4A1}"
            let bytes = Data([0xff, 0, 0x80])
            let result = try api.echo(Letter(payload: bytes, envelope: Messages.Envelope(text: text, active: true)))
            precondition(result.payload == bytes && result.envelope.active && result.envelope.text.utf8.elementsEqual(text.utf8))
            let returnedText = try api.text(text)
            let returnedBytes = try api.binary(bytes)
            precondition(returnedText.utf8.elementsEqual(text.utf8) && returnedBytes == bytes)

            do {
                _ = try api.text("bad result")
                preconditionFailure("Native provider returned invalid UTF-8 without an error")
            } catch let error as ObjcStatus {
                precondition(error.code == .invalidDescriptor)
            }

            try StoreService.clear()
        }

        print("Swift imported Objective-C text and bytes interop passed")
    }
}
