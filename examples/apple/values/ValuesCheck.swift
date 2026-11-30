import Foundation
import MessagesBindings
import PolyGlueNativeABI
import PolyGlueValuesFixture

@main
struct ValuesCheck {
    static func main() throws {
        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        try verifyCppProvider(context: context)
        try verifySwiftProvider(context: context)
        try check(polyglue_context_close(context))
        try check(polyglue_context_release(context))
        print("Swift text and bytes interop passed")
    }

    static func verifyCppProvider(context: polyglue_token) throws {
        var token = polyglue_token()
        try check(bind_cpp_value_store(context, &token))
        let owner = try PolyGlueProvider(retaining: token)
        try check(polyglue_provider_release(token))
        let api = try connect(Store.self, using: owner)
        try owner.close()

        let text = "\u{FEFF}e\u{0301}\u{0000}\u{1F4A1}"
        let bytes = Data([0xff, 0, 0x80])
        var original = bytes
        let response = try api.echo(input: Packet(payload: original, header: MessagesBindings.Header(text: text, active: true)))
        original[0] = 0
        precondition(response.payload == bytes && response.header.active)
        precondition(response.header.text.utf8.elementsEqual(text.utf8))

        let roundTripText = try api.text(input: text)
        let roundTripBytes = try api.binary(input: bytes)
        let emptyText = try api.text(input: "")
        let emptyBytes = try api.binary(input: Data())
        let length = try api.length(input: text)
        precondition(roundTripText.utf8.elementsEqual(text.utf8))
        precondition(roundTripBytes == bytes && emptyText.isEmpty && emptyBytes.isEmpty)
        precondition(length == text.utf8.count)

        do {
            _ = try api.text(input: "bad result")
            preconditionFailure("C++ returned invalid UTF-8 without an error")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_INVALID_DESCRIPTOR)
        }
    }

    static func verifySwiftProvider(context: polyglue_token) throws {
        let owner = try bind(SwiftValueStore(), in: context)
        let token = try owner.retainNativeOwner()
        try owner.close()
        try check(verify_foreign_value_store(token))
        try check(polyglue_provider_release(token))
    }

    static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
