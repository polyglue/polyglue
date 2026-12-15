import Foundation
import Transport

/// The Swift HttpTransport. URLSession runs every request on its own nonblocking loop, so a fetch suspends without holding a thread.
final class SwiftHttpTransport: HttpTransport {
    private let session: URLSession

    init() {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.timeoutIntervalForRequest = 5
        session = URLSession(configuration: configuration)
    }

    func fetch(input: HttpRequest, body: Data?) async throws -> HttpReply {
        guard let url = URL(string: input.url) else {
            throw URLError(.badURL)
        }

        var request = URLRequest(url: url)
        request.httpMethod = input.method
        request.httpBody = body

        for field in input.headers {
            request.addValue(field.value, forHTTPHeaderField: field.name)
        }

        let (data, response) = try await session.data(for: request)

        guard let reply = response as? HTTPURLResponse else {
            throw URLError(.badServerResponse)
        }

        let headers = reply.allHeaderFields.compactMap { name, value -> HttpHeader? in
            guard let name = name as? String, let value = value as? String else {
                return nil
            }

            return HttpHeader(name: name, value: value)
        }

        return HttpReply(status: Int32(reply.statusCode), headers: headers, body: data)
    }
}
