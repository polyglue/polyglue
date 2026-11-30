import Dispatch
import PolyGlueNativeABI
import ResultBindings
import ResultFixture

@main
enum ResultCheck {
    static func main() async throws {
        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        let control = context
        defer { precondition(polyglue_context_release(control) == POLYGLUE_OK) }

        try await verifyNativeProvider(control)
        try await verifySwiftProvider(control)

        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)
        var status = polyglue_context_close(control)

        while status == POLYGLUE_DRAIN_PENDING && clock.now < deadline {
            try await clock.sleep(for: .milliseconds(1))
            status = polyglue_context_close(control)
        }

        try check(status)
        print("Swift business results passed")
    }

    private static func verifyNativeProvider(_ context: polyglue_token) async throws {
        var token = polyglue_token()
        try check(polyglue_result_fixture_bind(context, &token))
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let client = try connect(LoginService.self, using: owner, in: context)
        let email = "name\0é🌐@example.org"
        let accepted = try await client.login(email: email, password: "test")
        let rejected = try await client.login(email: email, password: "")
        let loggedOut = try await client.logout()
        let valid = try client.validate(email: email)
        let invalid = try client.validate(email: "")

        guard case .success(let session) = accepted, session.userId.utf8.elementsEqual(email.utf8), case .failure(.InvalidCredentials) = rejected, case .success = loggedOut, case .success(42) = valid, case .failure(42) = invalid else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_DESCRIPTOR)
        }

        do {
            _ = try await client.login(email: "", password: "test")
            preconditionFailure("Expected a runtime error")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_PROVIDER_FAILED)
        }
    }

    private static func verifySwiftProvider(_ context: polyglue_token) async throws {
        let owner = try bind(SwiftLogin(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let status = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_result_fixture_verify(context, token))
            }
        }

        try check(status)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
