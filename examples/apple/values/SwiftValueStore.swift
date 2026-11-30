import Foundation
import MessagesBindings
import PolyGlueNativeABI

final class SwiftValueStore: Store, Sendable {
    func echo(input: Packet) throws -> Packet {
        input
    }

    func text(input: String) throws -> String {
        if input == "provider error" {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }

        return input
    }

    func binary(input: Data) throws -> Data {
        input
    }

    func length(input: String) throws -> UInt64 {
        UInt64(input.utf8.count)
    }
}
