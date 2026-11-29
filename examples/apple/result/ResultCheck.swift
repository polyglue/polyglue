import Dispatch
import PolyGlueNativeABI
import ResultBindings
import ResultFixture

@main
enum ResultCheck {
    static func main() async throws {
        var context = pg_token()
        try check(pg_context_open(&context))
        let control = context
        defer { precondition(pg_context_release(control) == PG_OK) }

        try await verifyNativeProvider(control)
        try await verifySwiftProvider(control)

        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)
        var status = pg_context_close(control)

        while status == PG_DRAIN_PENDING && clock.now < deadline {
            try await clock.sleep(for: .milliseconds(1))
            status = pg_context_close(control)
        }

        try check(status)
        print("Swift business results passed")
    }

    private static func verifyNativeProvider(_ context: pg_token) async throws {
        var token = pg_token()
        try check(pg_result_fixture_bind(context, &token))
        defer { precondition(pg_provider_release(token) == PG_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let client = try connect(LoginService.self, using: owner, in: context)
        let email = "name\0é🌐@example.org"
        let accepted = try await client.login(email: email, password: "test")
        let rejected = try await client.login(email: email, password: "")
        let loggedOut = try await client.logout()
        let valid = try client.validate(email: email)
        let invalid = try client.validate(email: "")

        guard case .success(let session) = accepted, session.userId.utf8.elementsEqual(email.utf8), case .failure(.InvalidCredentials) = rejected, case .success = loggedOut, case .success(42) = valid, case .failure(42) = invalid else {
            throw PolyGlueRuntimeError(status: PG_INVALID_DESCRIPTOR)
        }

        do {
            _ = try await client.login(email: "", password: "test")
            preconditionFailure("Expected a runtime error")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == PG_PROVIDER_FAILED)
        }
    }

    private static func verifySwiftProvider(_ context: pg_token) async throws {
        let owner = try bind(SwiftLogin(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(pg_provider_release(token) == PG_OK) }
        let status = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: pg_result_fixture_verify(context, token))
            }
        }

        try check(status)
    }

    private static func check(_ status: pg_status) throws {
        guard status == PG_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
