package polyglue.example.polyglue_flutter_audio

import polyglue.support.PolyGlueRuntimeError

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
