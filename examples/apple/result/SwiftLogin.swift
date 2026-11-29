import ResultBindings

final class SwiftLogin: LoginService {
    func login(email: String, password: String) async throws -> Result<Session, LoginError> {
        password.isEmpty ? .failure(.InvalidCredentials) : .success(Session(userId: email))
    }

    func logout() async throws -> PolyGlueVoidResult<String> {
        .failure("offline 🌐")
    }

    func validate(email: String) throws -> PolyGlueResult<Int32, Int32> {
        email.isEmpty ? .failure(42) : .success(42)
    }
}
