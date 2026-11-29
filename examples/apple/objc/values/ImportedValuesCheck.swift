import Foundation
import Messages
import PolyGlueValuesFixture

@main
struct ImportedValuesCheck {
    static func main() throws {
        var context = pg_token()
        precondition(pg_context_open(&context) == PG_OK)

        try autoreleasepool {
            var token = pg_token()
            precondition(bind_cpp_value_store(context, &token) == PG_OK)
            let owner = try ObjcProvider(retainingNativeOwner: token)
            precondition(pg_provider_release(token) == PG_OK)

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
                precondition(error.domain == PGObjcErrorDomain && error.code == Int(PG_INVALID_DESCRIPTOR))
            }

            try owner.close()
        }

        precondition(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK)
        print("Swift imported Objective-C text and bytes interop passed")
    }
}
