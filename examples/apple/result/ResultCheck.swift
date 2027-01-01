import Auth
import Dispatch
import PolyGlue

@main
enum ResultCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift business results passed")
    }

    private static func verifyNativeProvider() async throws {
        try LoginFixture.setService()
        let client = try ServiceRegistry.get(LoginService.self)
        let email = "name\0é🌐@example.org"
        let accepted = try await client.login(email: email, password: "test")
        let rejected = try await client.login(email: email, password: "")
        let loggedOut = try await client.logout()
        let valid = try client.validate(email: email)
        let invalid = try client.validate(email: "")

        guard case .success(let session) = accepted, session.userId.utf8.elementsEqual(email.utf8), case .failure(.invalidCredentials) = rejected, case .success = loggedOut, case .success(42) = valid, case .failure(42) = invalid else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }

        do {
            _ = try await client.login(email: "", password: "test")
            preconditionFailure("Expected a runtime error")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(LoginService.self, SwiftLogin())
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, any Error>) in
            DispatchQueue.global().async {
                continuation.resume(with: Result { try LoginFixture.verify() })
            }
        }

        try ServiceRegistry.clear(LoginService.self)
    }
}
