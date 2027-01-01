import Foundation
import PolyGlue
import Transport

@main
struct TransportCheck {
    // C++ drives the fixture cases through the Swift transport in the service slot, awaiting each fetch on URLSession's own loop.
    static func main() async throws {
        guard CommandLine.arguments.count == 2, let port = Int32(CommandLine.arguments[1]) else {
            preconditionFailure("usage: TransportCheck <fixture port>")
        }

        let transport = SwiftHttpTransport()
        try ServiceRegistry.set(HttpTransport.self, transport)
        let cases = try await TransportFixture.verify(port: port)
        try await verifyReplacement(transport: transport, port: port)
        print("Swift HTTP transport passed: \(cases)")
    }

    // Swift closes while one of its fetches is in flight. The C++ transport that took its place answers meanwhile, and the fetch still ends with its reply.
    static func verifyReplacement(transport: SwiftHttpTransport, port: Int32) async throws {
        try await TransportFixture.replaceDuringFetch(port: port)
        let closing = try close(timeoutMilliseconds: 50)
        let replaced = try await TransportFixture.fetchText(url: "replacement")
        _ = try await transport.fetch(input: HttpRequest(url: "http://127.0.0.1:\(port)/release", method: "GET", headers: []), body: nil)
        let held = try await TransportFixture.finishFetch()
        let closed = try close(timeoutMilliseconds: 5_000)

        guard closing == .drainPending, replaced == "replacement", held == "held", closed == .ok else {
            fatalError("Swift transport replacement failed: \(closing), \(replaced), \(held), \(closed)")
        }
    }

    static func close(timeoutMilliseconds: Swift.UInt64) throws -> PolyGlueStatus {
        do {
            try ServiceRegistry.close(timeoutMilliseconds: timeoutMilliseconds)
            return .ok
        } catch let error as PolyGlueRuntimeError {
            return error.status
        }
    }
}
