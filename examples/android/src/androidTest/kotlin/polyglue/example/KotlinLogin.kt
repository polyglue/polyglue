package polyglue.example

import auth.LoginError
import auth.LoginService
import auth.Session
import polyglue.support.kotlin.PolyGlueResult

internal class KotlinLogin : LoginService {
    override suspend fun login(email: String, password: String): PolyGlueResult<Session, LoginError> {
        return if (password.isEmpty()) PolyGlueResult.Failure(LoginError.INVALID_CREDENTIALS) else PolyGlueResult.Success(Session(email))
    }

    override suspend fun logout(): PolyGlueResult<Unit, String> = PolyGlueResult.Failure("offline 🌐")

    override fun validate(email: String): PolyGlueResult<Int, Int> {
        return if (email.isEmpty()) PolyGlueResult.Failure(42) else PolyGlueResult.Success(42)
    }
}
