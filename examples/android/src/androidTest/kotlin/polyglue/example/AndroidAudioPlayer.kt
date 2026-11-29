package polyglue.example

import android.media.MediaPlayer
import android.os.Looper
import java.io.FileInputStream
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlinx.coroutines.suspendCancellableCoroutine
import polyglue.generated.playback.AudioPlayer
import polyglue.support.PolyGlueRuntimeError

internal class AndroidAudioPlayer : AudioPlayer, AutoCloseable {
    private val player = MediaPlayer()
    private var preparing = false
    private var started = false

    override suspend fun play(url: String) {
        check(Looper.getMainLooper().isCurrentThread)
        check(!preparing)
        preparing = true
        started = false

        try {
            player.reset()
            FileInputStream(url).use { file -> player.setDataSource(file.fd) }
            suspendCancellableCoroutine<Unit> { callback ->
                player.setOnPreparedListener {
                    if (callback.isActive) {
                        callback.resume(Unit)
                    }
                }
                player.setOnErrorListener { _, _, _ ->
                    if (callback.isActive) {
                        callback.resumeWithException(PolyGlueRuntimeError(13))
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
        player.pause()
        check(!player.isPlaying)
        started = false
    }

    override fun close() {
        check(Looper.getMainLooper().isCurrentThread)
        player.release()
    }
}
