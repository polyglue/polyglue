package polyglue.example

import android.app.Instrumentation
import java.io.File
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.example.player.MediaPlayer
import polyglue.support.kotlin.ServiceRegistry

/** The C++ core starts with its silent player, then Kotlin sets a real one. Kotlin and C++ control the same service. */
internal object PlayerChecks {
    fun verify(instrumentation: Instrumentation) = runBlocking {
        check(nativeStart() == 0)

        withContext(Dispatchers.Default) {
            val tone = File.createTempFile("polyglue-player-", ".wav", instrumentation.targetContext.cacheDir)
            val kotlinPlayer = KotlinMediaPlayer()

            try {
                val player = ServiceRegistry.get(MediaPlayer::class)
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

                val position = DoubleArray(1)
                check(nativePosition(position) == 0 && position[0] >= 0) { "C++ reads the Kotlin player's position" }

                player.setVolume(0.25f)
                player.pause()
                val paused = player.status()
                check(!paused.playing && paused.volume == 0.25f) { "The paused state is visible" }
                ServiceRegistry.clear(MediaPlayer::class)
            } finally {
                kotlinPlayer.release()
                tone.delete()
            }
        }
    }

    private external fun nativeStart(): Int
    private external fun nativePlay(url: ByteArray): Int
    private external fun nativePosition(output: DoubleArray): Int
}
