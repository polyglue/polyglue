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
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.generated.services.MediaPlayer
import polyglue.generated.services.Translator
import polyglue.generated.services.clear
import polyglue.generated.services.contains
import polyglue.generated.services.get
import polyglue.generated.services.observe
import polyglue.generated.services.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

/** C++ sets a translator that Kotlin uses, and Kotlin sets a media player that C++ and Kotlin use and observe. */
internal object RegistryChecks {
    fun verify(instrumentation: Instrumentation) = runBlocking {
        check(nativeStart() == 0)
        useCppTranslator()
        shareKotlinPlayer(instrumentation)
    }

    private fun useCppTranslator() {
        ServiceRegistry.get(Translator::class).use { translator ->
            check(translator.translate("hello", "pt") == "olá")

            try {
                translator.translate("goodbye", "pt")
                error("An unknown phrase must fail")
            } catch (failure: PolyGlueRuntimeError) {
                check(failure.status == PolyGlueStatus.InvalidArgument)
            }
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
        val signals = Channel<Unit>(Channel.UNLIMITED)
        val watcher = launch { ServiceRegistry.observe(MediaPlayer::class).collect { signals.send(Unit) } }

        try {
            tone.writeBytes(AudioChecks.wave())
            val url = tone.toURI().toString()
            withTimeout(5_000) { signals.receive() }
            check(!ServiceRegistry.contains(MediaPlayer::class))

            ServiceRegistry.set(MediaPlayer::class, player, scope)
            withTimeout(5_000) { signals.receive() }
            check(ServiceRegistry.contains(MediaPlayer::class))
            check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == 0)

            ServiceRegistry.get(MediaPlayer::class).use { fromSlot ->
                fromSlot.play(url)
                fromSlot.pause()
            }

            ServiceRegistry.clear(MediaPlayer::class)
            withTimeout(5_000) { signals.receive() }
            check(!ServiceRegistry.contains(MediaPlayer::class))
            check(withContext(Dispatchers.IO) { nativePlayMedia(url.encodeToByteArray()) } == MISSING_SERVICE)
        } finally {
            watcher.cancelAndJoin()
            job.cancelAndJoin()
            withContext(main) { player.close() }
            tone.delete()
        }
    }

    private const val MISSING_SERVICE = 19

    private external fun nativeStart(): Int
    private external fun nativePlayMedia(url: ByteArray): Int
}
