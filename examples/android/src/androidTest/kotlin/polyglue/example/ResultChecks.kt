package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.auth.LoginError
import polyglue.generated.auth.LoginServiceBinding
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal object ResultChecks {
    fun verify(control: LongArray, context: PolyGlueContext) = runBlocking {
        withTimeout(15_000) {
            val nativeOwner = LongArray(4)
            check(nativeBind(control, nativeOwner) == 0)

            try {
                PolyGlueProvider.retainingNative(nativeOwner).use { owner ->
                    LoginServiceBinding.connect(owner, context) { login ->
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
                }
            } finally {
                check(nativeRelease(nativeOwner) == 0)
            }

            LoginServiceBinding.bind(KotlinLogin(), context, this).use { owner ->
                val ticket = owner.retainNativeOwner()

                try {
                    check(withContext(Dispatchers.IO) { nativeVerify(ticket) } == 0)
                } finally {
                    check(nativeRelease(ticket) == 0)
                }
            }

            val bytes = byteArrayOf(1, 2, 3)
            val success = PolyGlueResult.Success(bytes)
            val equivalent = PolyGlueResult.Success(byteArrayOf(1, 2, 3))
            bytes[0] = 0
            success.value[1] = 0
            check(success == equivalent && success.hashCode() == equivalent.hashCode())
        }
    }

    private external fun nativeBind(context: LongArray, output: LongArray): Int
    private external fun nativeRelease(owner: LongArray): Int
    private external fun nativeVerify(owner: LongArray): Int
}
