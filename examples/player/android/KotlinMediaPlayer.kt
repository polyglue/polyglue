package polyglue.example

import android.media.MediaPlayer as AndroidMediaPlayer
import android.net.Uri
import java.io.FileInputStream
import polyglue.example.player.MediaPlayer
import polyglue.example.player.PlayerStatus
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

/** Plays audio with Android's MediaPlayer. Other languages call it from their own threads, so every method holds the player's lock. */
internal class KotlinMediaPlayer : MediaPlayer {
    private val lock = Any()
    private var player: AndroidMediaPlayer? = null
    private var url: String? = null
    private var volume = 1f

    override fun load(url: String) {
        val path = Uri.parse(url).path ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
        val prepared = AndroidMediaPlayer()

        try {
            FileInputStream(path).use { file -> prepared.setDataSource(file.fd) }
            prepared.prepare()
        } catch (failure: Exception) {
            prepared.release()
            throw failure
        }

        synchronized(lock) {
            prepared.setVolume(volume, volume)
            player?.release()
            player = prepared
            this.url = url
        }
    }

    override fun play() {
        synchronized(lock) {
            val current = player ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidState)
            current.start()
        }
    }

    override fun pause() {
        synchronized(lock) {
            player?.pause()
        }
    }

    override fun seek(position: Double) {
        synchronized(lock) {
            player?.seekTo((position * 1000).toInt())
        }
    }

    override fun setVolume(volume: Float) {
        synchronized(lock) {
            player?.setVolume(volume, volume)
            this.volume = volume
        }
    }

    override fun status(): PlayerStatus = synchronized(lock) {
        val current = player
        PlayerStatus(url, current?.isPlaying ?: false, (current?.currentPosition ?: 0) / 1000.0, (current?.duration ?: 0) / 1000.0, volume)
    }

    fun release() {
        synchronized(lock) {
            player?.release()
            player = null
        }
    }
}
