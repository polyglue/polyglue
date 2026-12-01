package polyglue.example

import android.media.MediaPlayer
import android.net.Uri
import android.os.Looper
import java.io.FileInputStream
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.generated.playback.AudioPlayer
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal class AndroidAudioPlayer : AudioPlayer, AutoCloseable {
    private var player: MediaPlayer? = null
    private var preparing = false
    private var started = false

    override suspend fun play(url: String) {
        check(Looper.getMainLooper().isCurrentThread)
        check(!preparing)
        val source = Uri.parse(url)
        val path = source.path ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
        if (source.scheme != "file") {
            throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
        }

        val player = player ?: MediaPlayer().also { player = it }
        preparing = true
        started = false

        try {
            player.reset()
            FileInputStream(path).use { file -> player.setDataSource(file.fd) }
            suspendCancellableCoroutine<Unit> { callback ->
                player.setOnPreparedListener {
                    if (callback.isActive) {
                        callback.resume(Unit)
                    }
                }
                player.setOnErrorListener { _, _, _ ->
                    if (callback.isActive) {
                        callback.resumeWithException(PolyGlueRuntimeError(PolyGlueStatus.ProviderFailed))
                    }
                    true
                }
                player.prepareAsync()
            }
            player.isLooping = true
            player.start()
            check(player.isPlaying)
            started = true
        } finally {
            player.setOnPreparedListener(null)
            player.setOnErrorListener(null)
            preparing = false
        }
    }

    override suspend fun pause() {
        check(Looper.getMainLooper().isCurrentThread)
        check(started)
        val player = checkNotNull(player)
        player.pause()
        check(!player.isPlaying)
        started = false
    }

    override fun close() {
        check(Looper.getMainLooper().isCurrentThread)
        player?.release()
        player = null
        started = false
    }
}
