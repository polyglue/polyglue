package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.auth.LoginError
import polyglue.generated.auth.LoginService
import polyglue.generated.auth.clear
import polyglue.generated.auth.get
import polyglue.generated.auth.set
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

internal object ResultChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            check(nativeSetCpp() == 0)

            ServiceRegistry.get(LoginService::class).use { login ->
                val email = "name\u0000é🌐@example.org"
                val accepted = login.login(email, "test")
                check(accepted is PolyGlueResult.Success && accepted.value.userId == email)
                check(login.login(email, "") == PolyGlueResult.Failure(LoginError.InvalidCredentials))
                check(login.logout() == PolyGlueResult.Success(Unit))
                check(login.validate(email) == PolyGlueResult.Success(42))
                check(login.validate("") == PolyGlueResult.Failure(42))
                val failure = runCatching { login.login("", "test") }.exceptionOrNull()
                check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)
            }

            ServiceRegistry.set(LoginService::class, KotlinLogin(), this)
            check(withContext(Dispatchers.IO) { nativeVerify() } == 0)
            ServiceRegistry.clear(LoginService::class)

            val bytes = byteArrayOf(1, 2, 3)
            val success = PolyGlueResult.Success(bytes)
            val equivalent = PolyGlueResult.Success(byteArrayOf(1, 2, 3))
            bytes[0] = 0
            success.value[1] = 0
            check(success == equivalent && success.hashCode() == equivalent.hashCode())
        }
    }

    private external fun nativeSetCpp(): Int
    private external fun nativeVerify(): Int
}
