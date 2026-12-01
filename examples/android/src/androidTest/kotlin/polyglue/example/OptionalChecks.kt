package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.preferences.Preferences
import polyglue.generated.preferences.ProfileMode
import polyglue.generated.preferences.ProfileSettings
import polyglue.generated.preferences.Search
import polyglue.generated.preferences.Selection
import polyglue.generated.preferences.clear
import polyglue.generated.preferences.get
import polyglue.generated.preferences.set
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

internal object OptionalChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            val defaults = ProfileSettings(accountId = 7uL)
            val absent = ProfileSettings(biography = null, accountId = 8uL)
            val empty = ProfileSettings(biography = "", accountId = 9uL)
            check(defaults.biography == "New user\u0000💡" && defaults.accountId == 7uL)
            check(defaults.retryCount == Long.MIN_VALUE && !defaults.disabled)
            check(defaults.scale.toRawBits() == Int.MIN_VALUE && defaults.mode == ProfileMode.Ready)
            check(defaults.attachment == null && absent.biography == null && empty.biography == "")

            check(nativeSetCpp() == 0)

            ServiceRegistry.get(Preferences::class).use { preferences ->
                check(preferences.select(Search()) == null)
                check(preferences.select(Search(Selection())) == Selection())

                val bytes = byteArrayOf(0, -1)
                val expected = Selection(label = "", enabled = false, limit = 0, attachment = bytes)
                bytes.fill(7)
                val present = preferences.select(Search(expected))
                check(present == expected && present?.attachment.contentEquals(byteArrayOf(0, -1)))
                present?.attachment?.fill(9)
                check(present?.attachment.contentEquals(byteArrayOf(0, -1)))
                check(Selection(attachment = byteArrayOf()) != Selection())

                check(preferences.lookup(null) == null)
                check(preferences.lookup("") == "")
                check(preferences.lookup("é\u0000💡") == "é\u0000💡")
                check(preferences.probe(null) == PolyGlueResult.Success(null))
                check(preferences.probe(-1) == PolyGlueResult.Failure(null))
                val failure = runCatching { preferences.lookup("fail") }.exceptionOrNull()
                check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)
            }

            ServiceRegistry.set(Preferences::class, KotlinPreferences(), this)
            check(withContext(Dispatchers.IO) { nativeVerify() } == 0)
            ServiceRegistry.clear(Preferences::class)
        }
    }

    private external fun nativeSetCpp(): Int
    private external fun nativeVerify(): Int
}
