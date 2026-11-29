package polyglue.example

import android.app.Instrumentation
import android.os.Handler
import android.os.Looper
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executor
import java.util.concurrent.RejectedExecutionException
import kotlin.math.PI
import kotlin.math.sin
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.asCoroutineDispatcher
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withContext
import polyglue.generated.playback.AudioPlayerBinding
import polyglue.support.PolyGlueContext

internal object AudioChecks {
    fun verify(instrumentation: Instrumentation, control: LongArray, context: PolyGlueContext) = runBlocking {
        val handler = Handler(Looper.getMainLooper())
        val dispatcher = Executor { task ->
            if (!handler.post(task)) {
                throw RejectedExecutionException()
            }
        }.asCoroutineDispatcher()
        val job = SupervisorJob()
        val scope = CoroutineScope(dispatcher + job)
        val tone = File.createTempFile("polyglue-tone-", ".wav", instrumentation.targetContext.cacheDir)

        try {
            tone.writeBytes(wave())
            val player = withContext(dispatcher) { AndroidAudioPlayer() }

            try {
                AudioPlayerBinding.bind(player, context, scope).use { owner ->
                    val token = owner.retainNativeOwner()
                    try {
                        val source = tone.toURI().toString().encodeToByteArray()
                        check(verifyPlayback(control, token, source) == 0)
                        job.cancelAndJoin()
                        check(verifyPlayback(control, token, source) == 14)
                    } finally {
                        check(releaseNative(token) == 0)
                    }
                }
            } finally {
                job.cancelAndJoin()
                withContext(dispatcher) { player.close() }
            }
        } finally {
            tone.delete()
        }
    }

    private fun wave(): ByteArray {
        val sampleRate = 8000
        val samples = sampleRate / 2
        val dataSize = samples * 2
        val buffer = ByteBuffer.allocate(44 + dataSize).order(ByteOrder.LITTLE_ENDIAN)
        buffer.put("RIFF".encodeToByteArray())
        buffer.putInt(36 + dataSize)
        buffer.put("WAVEfmt ".encodeToByteArray())
        buffer.putInt(16)
        buffer.putShort(1)
        buffer.putShort(1)
        buffer.putInt(sampleRate)
        buffer.putInt(sampleRate * 2)
        buffer.putShort(2)
        buffer.putShort(16)
        buffer.put("data".encodeToByteArray())
        buffer.putInt(dataSize)
        repeat(samples) { sample ->
            buffer.putShort((sin(2 * PI * 440 * sample / sampleRate) * 1024).toInt().toShort())
        }
        return buffer.array()
    }

    private external fun verifyPlayback(context: LongArray, owner: LongArray, path: ByteArray): Int
    private external fun releaseNative(owner: LongArray): Int
}
