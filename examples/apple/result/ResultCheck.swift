import Dispatch
import PolyGlueNativeABI
import ResultBindings
import ResultFixture

@main
enum ResultCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift business results passed")
    }

    private static func verifyNativeProvider() async throws {
        try check(polyglue_result_fixture_set_service())
        let client = try ServiceRegistry.get(LoginService.self)
        let email = "name\0é🌐@example.org"
        let accepted = try await client.login(email: email, password: "test")
        let rejected = try await client.login(email: email, password: "")
        let loggedOut = try await client.logout()
        let valid = try client.validate(email: email)
        let invalid = try client.validate(email: "")

        guard case .success(let session) = accepted, session.userId.utf8.elementsEqual(email.utf8), case .failure(.InvalidCredentials) = rejected, case .success = loggedOut, case .success(42) = valid, case .failure(42) = invalid else {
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
        let status = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_result_fixture_verify_service())
            }
        }

        try check(status)
        try ServiceRegistry.clear(LoginService.self)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
