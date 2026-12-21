package polyglue.example

import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.async
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import async_example.Message
import async_example.Messages
import async_example.MessageText
import async_example.Reading
import async_example.Sensor
import async_example.get
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

internal object AsyncChecks {
    fun verify() = runBlocking {
        withTimeout(15_000) {
            check(setCppSensor() == 0)

            val sensor = ServiceRegistry.get(Sensor::class)
            check(sensor.count() == 7u)
            val calibrated = sensor.calibrate(Reading(ULong.MAX_VALUE, 17), -3)
            check(calibrated.sensor == ULong.MAX_VALUE && calibrated.value == 14)
            sensor.reset()

            check(setCppMessages() == 0)

            val messages = ServiceRegistry.get(Messages::class)
            val text = "Olá\u0000🌎"
            check(messages.text(text) == text)
            val failure = runCatching { messages.text("reject") }.exceptionOrNull()
            check(failure is PolyGlueRuntimeError && failure.status == PolyGlueStatus.ProviderFailed)
            check(failure.details?.message == "The message was rejected")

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

    private external fun setCppSensor(): Int
    private external fun setCppMessages(): Int
    private external fun nativeEchoPending(): Boolean
    private external fun nativeFinishEcho(): Int
}
