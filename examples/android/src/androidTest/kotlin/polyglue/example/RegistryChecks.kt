package polyglue.example

import android.app.Instrumentation
import android.os.Handler
import android.os.Looper
import java.io.File
import java.util.concurrent.Executor
import java.util.concurrent.RejectedExecutionException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import services.MediaPlayer
import services.Translator
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

/** C++ sets a translator that Kotlin uses, and Kotlin sets a media player that C++ and Kotlin use. The JNI global references the support holds return to their baseline after replacement and clear. */
internal object RegistryChecks {
    fun verify(instrumentation: Instrumentation) = runBlocking {
        check(nativeStart() == 0)
        useCppTranslator()
        shareKotlinPlayer(instrumentation)
    }

    private fun useCppTranslator() {
        val translator = ServiceRegistry.get(Translator::class)
        check(translator.translate("hello", "pt") == "olá")

        try {
            translator.translate("goodbye", "pt")
            error("An unknown phrase must fail")
        } catch (failure: PolyGlueRuntimeError) {
            check(failure.status == PolyGlueStatus.InvalidArgument)
        }
    }

    private suspend fun shareKotlinPlayer(instrumentation: Instrumentation) = withContext(Dispatchers.Default) {
        val handler = Handler(Looper.getMainLooper())
        val main = Executor { task ->
            if (!handler.post(task)) {
                throw RejectedExecutionException()
            }
        }.asCoroutineDispatcher()
        val job = SupervisorJob()
        val scope = CoroutineScope(main + job)
        val tone = File.createTempFile("polyglue-registry-", ".wav", instrumentation.targetContext.cacheDir)
        val player = withContext(main) { AsyncKotlinPlayer() }
        val replacement = withContext(main) { AsyncKotlinPlayer() }
        val baseline = nativeGlobalReferences()

        try {
            tone.writeBytes(AudioChecks.wave())
            val url = tone.toURI().toString()
            check(!ServiceRegistry.contains(MediaPlayer::class))

            ServiceRegistry.set(MediaPlayer::class, player, scope)
            check(ServiceRegistry.contains(MediaPlayer::class))
            val withPlayer = nativeGlobalReferences()
            check(withPlayer > baseline)
            check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == 0)

            val fromSlot = ServiceRegistry.get(MediaPlayer::class)
            fromSlot.play(url)
            fromSlot.pause()

            ServiceRegistry.set(MediaPlayer::class, replacement, scope)
            awaitGlobalReferences(withPlayer)

            ServiceRegistry.clear(MediaPlayer::class)
            check(!ServiceRegistry.contains(MediaPlayer::class))
            awaitGlobalReferences(baseline)
            check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == MISSING_SERVICE)
        } finally {
            job.cancelAndJoin()
            withContext(main) {
                player.release()
                replacement.release()
            }
            tone.delete()
        }

        awaitGlobalReferences(baseline)
    }

    // A released provider drops its global reference on the thread that released it, or on the next drain when that thread has no JVM.
    private suspend fun awaitGlobalReferences(expected: Long) {
        withTimeout(5_000) {
            while (true) {

                if (nativeGlobalReferences() == expected) {
                    break
                }

                delay(10)
            }
        }
    }

    private const val MISSING_SERVICE = 19

    private external fun nativeStart(): Int
    private external fun nativePlayMedia(url: ByteArray): Int
    private external fun nativeGlobalReferences(): Long
}
