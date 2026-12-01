import Foundation
import MessagesBindings
import PolyGlueNativeABI
import PolyGlueValuesFixture

@main
struct ValuesCheck {
    static func main() throws {
        try verifyCppProvider()
        try verifySwiftProvider()
        print("Swift text and bytes interop passed")
    }

    static func verifyCppProvider() throws {
        try check(set_cpp_value_store_service())
        let api = try ServiceRegistry.get(Store.self)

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
            precondition(error.status == .invalidDescriptor)
        }
    }

    static func verifySwiftProvider() throws {
        try ServiceRegistry.set(Store.self, SwiftValueStore())
        try check(verify_value_store_service())
        try ServiceRegistry.clear(Store.self)
    }

    static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
