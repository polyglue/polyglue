package polyglue.example

import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.preferences.PreferencesBinding
import polyglue.generated.preferences.ProfileMode
import polyglue.generated.preferences.ProfileSettings
import polyglue.generated.preferences.Search
import polyglue.generated.preferences.Selection
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueResult
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal object OptionalChecks {
    fun verify(control: LongArray, context: PolyGlueContext) = runBlocking {
        withTimeout(15_000) {
            val defaults = ProfileSettings(accountId = 7uL)
            val absent = ProfileSettings(biography = null, accountId = 8uL)
            val empty = ProfileSettings(biography = "", accountId = 9uL)
            check(defaults.biography == "New user\u0000💡" && defaults.accountId == 7uL)
            check(defaults.retryCount == Long.MIN_VALUE && !defaults.disabled)
            check(defaults.scale.toRawBits() == Int.MIN_VALUE && defaults.mode == ProfileMode.Ready)
            check(defaults.attachment == null && absent.biography == null && empty.biography == "")

            val nativeOwner = LongArray(4)
            check(nativeBind(control, nativeOwner) == 0)

            try {
                PolyGlueProvider.retainingNative(nativeOwner).use { owner ->
                    PreferencesBinding.connect(owner, context) { preferences ->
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
                }
            } finally {
                check(nativeRelease(nativeOwner) == 0)
            }

            PreferencesBinding.bind(KotlinPreferences(), context, this).use { owner ->
                val ticket = owner.retainNativeOwner()

                try {
                    check(withContext(Dispatchers.IO) { nativeVerify(ticket) } == 0)
                } finally {
                    check(nativeRelease(ticket) == 0)
                }
            }
        }
    }

    private external fun nativeBind(context: LongArray, output: LongArray): Int
    private external fun nativeRelease(owner: LongArray): Int
    private external fun nativeVerify(owner: LongArray): Int
}
