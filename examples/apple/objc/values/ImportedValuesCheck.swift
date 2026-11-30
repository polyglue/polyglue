import Foundation
import Messages
import PolyGlueValuesFixture

@main
struct ImportedValuesCheck {
    static func main() throws {
        var context = polyglue_token()
        precondition(polyglue_context_open(&context) == POLYGLUE_OK)

        try autoreleasepool {
            var token = polyglue_token()
            precondition(bind_cpp_value_store(context, &token) == POLYGLUE_OK)
            let owner = try ObjcProvider(retainingNativeOwner: token)
            precondition(polyglue_provider_release(token) == POLYGLUE_OK)

            var error: NSError?
            guard let api = connectStore(owner, error: &error) else {
                preconditionFailure("Missing imported store")
            }

            let text = "\u{FEFF}e\u{0301}\u{0000}\u{1F4A1}"
            let bytes = Data([0xff, 0, 0x80])
            let result = try api.echo(Packet(payload: bytes, header: Messages.Header(text: text, active: true)))
            precondition(result.payload == bytes && result.header.active && result.header.text.utf8.elementsEqual(text.utf8))
            let returnedText = try api.text(text)
            let returnedBytes = try api.binary(bytes)
            precondition(returnedText.utf8.elementsEqual(text.utf8) && returnedBytes == bytes)

            do {
                _ = try api.text("bad result")
                preconditionFailure("Native provider returned invalid UTF-8 without an error")
            } catch let error as NSError {
                precondition(error.domain == PolyGlueObjcErrorDomain && error.code == Int(POLYGLUE_INVALID_DESCRIPTOR))
            }

            try owner.close()
        }

        precondition(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK)
        print("Swift imported Objective-C text and bytes interop passed")
    }
}
