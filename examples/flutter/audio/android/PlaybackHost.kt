package polyglue.example.polyglue_flutter_audio

import polyglue.generated.playback.PlaybackOwner
import polyglue.generated.playback.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.ServiceRegistry

internal object PlaybackHost {
    private var session: PlaybackSession? = null

    fun load() {
        System.loadLibrary("playback")
    }

    @JvmStatic
    @Synchronized
    fun set(): Int {
        if (session != null) {
            return 4
        }

        return try {
            val next = PlaybackSession()
            next.set()
            session = next
            0
        } catch (error: PolyGlueRuntimeError) {
            error.status.code
        }
    }

    // Sets the Kotlin layer of the three-layer sample and returns the C ABI status code, because Dart reaches it through the native library.
    @JvmStatic
    fun setOwner(): Int =
        try {
            ServiceRegistry.set(PlaybackOwner::class, KotlinPlaybackOwner())
            0
        } catch (error: PolyGlueRuntimeError) {
            error.status.code
        }

    fun close(completed: () -> Unit) {
        val closing = synchronized(this) {
            session.also { session = null }
        }

        if (closing == null) {
            completed()
            return
        }

        closing.close(completed)
    }
}
