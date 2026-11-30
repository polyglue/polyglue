package polyglue.example

import android.media.MediaPlayer as AndroidMediaPlayer
import android.net.Uri
import android.os.Handler
import android.os.Looper
import java.io.FileInputStream
import polyglue.example.player.MediaPlayer
import polyglue.example.player.PlayerStatus
import polyglue.example.player.notify
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.ServiceRegistry

/** Plays audio with Android's MediaPlayer. Other languages call it from their own threads, so every method holds the player's lock, and a main-thread ticker announces progress while it plays. */
internal class KotlinMediaPlayer : MediaPlayer {
    private val lock = Any()
    private val ticker = Handler(Looper.getMainLooper())
    private val tick = object : Runnable {
        override fun run() {
            ServiceRegistry.notify(MediaPlayer::class)
            ticker.postDelayed(this, 250)
        }
    }
    private var player: AndroidMediaPlayer? = null
    private var url: String? = null
    private var volume = 1f

    override fun load(url: String) {
        val path = Uri.parse(url).path ?: throw PolyGlueRuntimeError(INVALID_ARGUMENT)
        val prepared = AndroidMediaPlayer()
        FileInputStream(path).use { file -> prepared.setDataSource(file.fd) }
        prepared.prepare()

        synchronized(lock) {
            player?.release()
            player = prepared
            this.url = url
        }

        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun play() {
        synchronized(lock) {
            val current = player ?: throw PolyGlueRuntimeError(INVALID_STATE)
            current.start()
        }

        ticker.post(tick)
        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun pause() {
        synchronized(lock) {
            player?.pause()
        }

        ticker.removeCallbacks(tick)
        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun seek(position: Double) {
        synchronized(lock) {
            player?.seekTo((position * 1000).toInt())
        }

        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun setVolume(volume: Float) {
        synchronized(lock) {
            player?.setVolume(volume, volume)
            this.volume = volume
        }

        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun status(): PlayerStatus = synchronized(lock) {
        val current = player
        PlayerStatus(url, current?.isPlaying ?: false, (current?.currentPosition ?: 0) / 1000.0, (current?.duration ?: 0) / 1000.0, volume)
    }

    override fun close() {
        ticker.removeCallbacks(tick)

        synchronized(lock) {
            player?.release()
            player = null
        }
    }

    private companion object {
        const val INVALID_ARGUMENT = 1
        const val INVALID_STATE = 9
    }
}
