package polyglue.example

import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.async
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import polyglue.generated.async_example.Message
import polyglue.generated.async_example.Messages
import polyglue.generated.async_example.MessageText
import polyglue.generated.async_example.Reading
import polyglue.generated.async_example.Sensor
import polyglue.generated.async_example.get
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

internal object AsyncChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            check(setCppSensor() == 0)

            ServiceRegistry.get(Sensor::class).use { sensor ->
                check(sensor.count() == 7u)
                val calibrated = sensor.calibrate(Reading(ULong.MAX_VALUE, 17), -3)
                check(calibrated.sensor == ULong.MAX_VALUE && calibrated.value == 14)
                sensor.reset()
            }

            check(setCppMessages() == 0)

            ServiceRegistry.get(Messages::class).use { messages ->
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
    }

    private external fun setCppSensor(): Int
    private external fun setCppMessages(): Int
    private external fun nativeEchoPending(): Boolean
    private external fun nativeFinishEcho(): Int
}
