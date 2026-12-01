package polyglue.example.polyglue_flutter_audio

import android.os.Handler
import android.os.Looper
import java.util.concurrent.Executor
import java.util.concurrent.RejectedExecutionException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.launch
import polyglue.example.AndroidAudioPlayer
import polyglue.generated.playback.AudioPlayer
import polyglue.generated.playback.set
import polyglue.support.ServiceRegistry

internal class PlaybackSession {
    private val handler = Handler(Looper.getMainLooper())
    private val dispatcher = Executor { task ->
        if (!handler.post(task)) {
            throw RejectedExecutionException()
        }
    }.asCoroutineDispatcher()
    private val job = SupervisorJob()
    private val player = AndroidAudioPlayer()

    fun set() {
        ServiceRegistry.set(AudioPlayer::class, player, CoroutineScope(dispatcher + job))
    }

    fun close(completed: () -> Unit) {
        CoroutineScope(dispatcher).launch {
            job.cancelAndJoin()
            player.close()
            completed()
        }
    }
}
