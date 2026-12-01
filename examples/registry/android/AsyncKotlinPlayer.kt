package polyglue.example

import android.media.MediaPlayer as AndroidMediaPlayer
import android.net.Uri
import android.os.Looper
import java.io.FileInputStream
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.generated.services.MediaPlayer
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

/** Plays audio with Android's MediaPlayer on the main thread, which the registration's coroutine scope provides. */
internal class AsyncKotlinPlayer : MediaPlayer {
    private var player: AndroidMediaPlayer? = null

    override suspend fun play(url: String) {
        check(Looper.getMainLooper().isCurrentThread)
        val source = Uri.parse(url)
        val path = source.path

        if (source.scheme != "file" || path == null) {
            throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
        }

        val player = player ?: AndroidMediaPlayer().also { player = it }
        player.reset()
        FileInputStream(path).use { file -> player.setDataSource(file.fd) }
        prepare(player)
        player.start()
    }

    override suspend fun pause() {
        check(Looper.getMainLooper().isCurrentThread)
        checkNotNull(player).pause()
    }

    override fun close() {
        check(Looper.getMainLooper().isCurrentThread)
        player?.release()
        player = null
    }

    private suspend fun prepare(player: AndroidMediaPlayer) {
        try {
            suspendCancellableCoroutine<Unit> { continuation ->
                player.setOnPreparedListener {
                    if (continuation.isActive) {
                        continuation.resume(Unit)
                    }
                }
                player.setOnErrorListener { _, _, _ ->
                    if (continuation.isActive) {
                        continuation.resumeWithException(PolyGlueRuntimeError(PolyGlueStatus.ProviderFailed))
                    }

                    true
                }
                player.prepareAsync()
            }
        } finally {
            player.setOnPreparedListener(null)
            player.setOnErrorListener(null)
        }
    }
}
