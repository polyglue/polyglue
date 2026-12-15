import Foundation
import Transport

@main
struct TransportCheck {
    // C++ drives the fixture cases through the Swift transport in the service slot, awaiting each fetch on URLSession's own loop.
    static func main() async throws {
        guard CommandLine.arguments.count == 2, let port = Int32(CommandLine.arguments[1]) else {
            preconditionFailure("usage: TransportCheck <fixture port>")
        }

        try ServiceRegistry.set(HttpTransport.self, SwiftHttpTransport())
        let cases = try await TransportFixture.verify(port: port)
        try ServiceRegistry.clear(HttpTransport.self)
        print("Swift HTTP transport passed: \(cases)")
    }
}
