import Foundation
import HttpBindings

@main
struct HttpCheck {
    // Swift calls the C++ client through async operations, sends a request body as a DataRef without copying it, and reads each response body as a shared DataRef.
    static func main() async throws {
        guard CommandLine.arguments.count == 2, let port = Int(CommandLine.arguments[1]) else {
            preconditionFailure("usage: HttpCheck <fixture port>")
        }

        let base = "http://127.0.0.1:\(port)"
        let client = try HttpClient.create(deadline: PolyGlueDuration(nanoseconds: 5_000_000_000))

        let hello = try await client.request(input: HttpRequest(url: "\(base)/hello", method: "GET", headers: []))
        let helloStatus = try hello.status()
        let helloBody = try hello.body().bytes()
        precondition(helloStatus == 200 && helloBody == Data("hello".utf8), "a plain response")

        let chunks = try await client.request(input: HttpRequest(url: "\(base)/chunks", method: "GET", headers: []))
        let chunksBody = try chunks.body().bytes()
        precondition(chunksBody == Data("hello, chunks".utf8), "a chunked response")

        let missing = try await client.request(input: HttpRequest(url: "\(base)/missing", method: "GET", headers: []))
        let missingStatus = try missing.status()
        precondition(missingStatus == 404, "a 404 is still a response")

        // The request body is read in place, so the only copy is the response body the client takes from its socket buffer.
        let payload = try PolyGlueData.copy(Data(repeating: 7, count: 65_536))
        let before = PolyGlueData.copyCount()
        let echoed = try await client.send(input: HttpRequest(url: "\(base)/echo", method: "POST", headers: []), body: payload)
        let after = PolyGlueData.copyCount()
        let echoedBody = try echoed.body().bytes()
        let headers = try echoed.headers()
        precondition(after.copies == before.copies + 1 && echoedBody == Data(repeating: 7, count: 65_536), "the body crosses without a copy")
        precondition(headers.contains { $0.name == "X-Body" && $0.value == "present" }, "a sent body is present")

        do {
            _ = try await client.request(input: HttpRequest(url: "https://127.0.0.1:\(port)/hello", method: "GET", headers: []))
            preconditionFailure("https was accepted")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .invalidArgument, "https is rejected")
        }

        print("Swift HTTP client passed")
    }
}
