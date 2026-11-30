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
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.generated.services.MediaPlayer
import polyglue.generated.services.Translator
import polyglue.generated.services.contains
import polyglue.generated.services.get
import polyglue.generated.services.register
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.ServiceRegistry

/** C++ registers a translator that Kotlin uses, and Kotlin registers a media player that C++ and Kotlin use. */
internal object RegistryChecks {
    fun verify(instrumentation: Instrumentation) = runBlocking {
        check(nativeStart() == 0)

        try {
            useCppTranslator()
            shareKotlinPlayer(instrumentation)
        } finally {
            check(withContext(Dispatchers.IO) { nativeStop() } == 0)
        }
    }

    private fun useCppTranslator() {
        ServiceRegistry.global.get(Translator::class).use { translator ->
            check(translator.translate("hello", "pt") == "olá")

            try {
                translator.translate("goodbye", "pt")
                error("An unknown phrase must fail")
            } catch (failure: PolyGlueRuntimeError) {
                check(failure.status == 1)
            }
        }
    }

    private suspend fun shareKotlinPlayer(instrumentation: Instrumentation) {
        val handler = Handler(Looper.getMainLooper())
        val main = Executor { task ->
            if (!handler.post(task)) {
                throw RejectedExecutionException()
            }
        }.asCoroutineDispatcher()
        val job = SupervisorJob()
        val scope = CoroutineScope(main + job)
        val tone = File.createTempFile("polyglue-registry-", ".wav", instrumentation.targetContext.cacheDir)
        val player = withContext(main) { KotlinMediaPlayer() }

        try {
            tone.writeBytes(AudioChecks.wave())
            val url = tone.toURI().toString()
            val registry = ServiceRegistry.global
            check(!registry.contains(MediaPlayer::class))

            registry.register(MediaPlayer::class, player, scope).use { registration ->
                check(registry.contains(MediaPlayer::class))
                check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == 0)

                registry.get(MediaPlayer::class).use { fromRegistry ->
                    fromRegistry.play(url)
                    fromRegistry.pause()
                }

                registration.unregister()
                check(!registry.contains(MediaPlayer::class))
                check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == 22)
            }
        } finally {
            job.cancelAndJoin()
            withContext(main) { player.close() }
            tone.delete()
        }
    }

    private external fun nativeStart(): Int
    private external fun nativePlayMedia(url: ByteArray): Int
    private external fun nativeStop(): Int
}
