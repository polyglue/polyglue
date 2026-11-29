package polyglue.example

import polyglue.generated.auth.LoginError
import polyglue.generated.auth.LoginService
import polyglue.generated.auth.Session
import polyglue.support.PolyGlueResult

internal class KotlinLogin : LoginService {
    override suspend fun login(email: String, password: String): PolyGlueResult<Session, LoginError> {
        return if (password.isEmpty()) PolyGlueResult.Failure(LoginError.InvalidCredentials) else PolyGlueResult.Success(Session(email))
    }

    override suspend fun logout(): PolyGlueResult<Unit, String> = PolyGlueResult.Failure("offline 🌐")

    override fun validate(email: String): PolyGlueResult<Int, Int> {
        return if (email.isEmpty()) PolyGlueResult.Failure(42) else PolyGlueResult.Success(42)
    }
}
