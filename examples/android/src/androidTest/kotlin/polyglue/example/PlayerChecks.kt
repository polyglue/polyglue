package polyglue.example

import android.app.Instrumentation
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import polyglue.example.player.MediaPlayer
import polyglue.example.player.clear
import polyglue.example.player.get
import polyglue.example.player.observe
import polyglue.example.player.set
import polyglue.support.ServiceRegistry

/** The C++ core starts with its silent player, then Kotlin sets a real one. Kotlin and C++ control the same service, and Kotlin watches it change. */
internal object PlayerChecks {
    fun verify(instrumentation: Instrumentation) = runBlocking {
        check(nativeStart() == 0)

        withContext(Dispatchers.Default) {
            val signals = Channel<Unit>(Channel.CONFLATED)
            val watcher = launch { ServiceRegistry.observe(MediaPlayer::class).collect { signals.send(Unit) } }
            val tone = File.createTempFile("polyglue-player-", ".wav", instrumentation.targetContext.cacheDir)
            val kotlinPlayer = KotlinMediaPlayer()

            try {
                withTimeout(5_000) { signals.receive() }

                ServiceRegistry.get(MediaPlayer::class).use { player ->
                    player.load("file:///music/song.mp3")
                    player.play()
                    val silent = player.status()
                    check(silent.playing && silent.length == 180.0) { "The C++ silent player answers first" }

                    tone.writeBytes(AudioChecks.wave())
                    val url = tone.toURI().toString()
                    ServiceRegistry.set(MediaPlayer::class, kotlinPlayer)
                    check(nativePlay(url.encodeToByteArray()) == 0) { "C++ plays the URL on the Kotlin player" }

                    val playing = player.status()
                    check(playing.playing && playing.url == url && playing.length > 0.4) { "Kotlin reads the state C++ caused" }
                    withTimeout(5_000) { signals.receive() }

                    val position = DoubleArray(1)
                    check(nativePosition(position) == 0 && position[0] >= 0) { "C++ reads the Kotlin player's position" }

                    player.setVolume(0.25f)
                    player.pause()
                    val paused = player.status()
                    check(!paused.playing && paused.volume == 0.25f) { "The paused state is visible" }
                    ServiceRegistry.clear(MediaPlayer::class)
                }
            } finally {
                watcher.cancelAndJoin()
                kotlinPlayer.close()
                tone.delete()
            }
        }
    }

    private external fun nativeStart(): Int
    private external fun nativePlay(url: ByteArray): Int
    private external fun nativePosition(output: DoubleArray): Int
}
