package polyglue.example

import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.async
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.generated.async_example.Message
import polyglue.generated.async_example.MessagesBinding
import polyglue.generated.async_example.MessageText
import polyglue.generated.async_example.Reading
import polyglue.generated.async_example.SensorBinding
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal object AsyncChecks {
    fun verify(control: LongArray, context: PolyGlueContext) = runBlocking {
        withTimeout(15_000) {
            val sensorOwner = LongArray(4)
            check(nativeBind(control, false, sensorOwner) == 0)

            try {
                PolyGlueProvider.retainingNative(sensorOwner).use { owner ->
                    SensorBinding.connect(owner, context) { sensor ->
                        check(sensor.count() == 7u)
                        val calibrated = sensor.calibrate(Reading(ULong.MAX_VALUE, 17), -3)
                        check(calibrated.sensor == ULong.MAX_VALUE && calibrated.value == 14)
                        sensor.reset()
                    }
                }
            } finally {
                check(nativeRelease(sensorOwner) == 0)
            }

            val messagesOwner = LongArray(4)
            check(nativeBind(control, true, messagesOwner) == 0)

            try {
                PolyGlueProvider.retainingNative(messagesOwner).use { owner ->
                    MessagesBinding.connect(owner, context) { messages ->
                        val text = "Olá\u0000🌎"
                        check(messages.text(text) == text)
                        val failure = runCatching { messages.text("reject") }.exceptionOrNull()
                        check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)

                        val bytes = byteArrayOf(0, -1, 42)
                        val input = Message(MessageText(text), bytes)
                        val caller = Thread.currentThread()
                        val echo = async(start = CoroutineStart.UNDISPATCHED) {
                            val output = messages.echo(input)
                            check(Thread.currentThread() === caller)
                            output
                        }
                        check(nativeEchoPending() && !echo.isCompleted)
                        bytes.fill(55)

                        check(nativeFinishEcho() == 0)

                        val output = echo.await()
                        check(output.text.value == text && output.data.contentEquals(byteArrayOf(0, -1, 42)))
                        val cancelled = async(start = CoroutineStart.UNDISPATCHED) { messages.echo(input) }
                        check(nativeEchoPending() && !cancelled.isCompleted)
                        cancelled.cancelAndJoin()
                        check(cancelled.isCancelled && nativeFinishEcho() == 14 && !nativeEchoPending())
                    }
                }
            } finally {
                check(nativeRelease(messagesOwner) == 0)
            }
        }
    }

    private external fun nativeBind(context: LongArray, messages: Boolean, output: LongArray): Int
    private external fun nativeRelease(owner: LongArray): Int
    private external fun nativeEchoPending(): Boolean
    private external fun nativeFinishEcho(): Int
}
