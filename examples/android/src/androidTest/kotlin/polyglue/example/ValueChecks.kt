package polyglue.example

import messages.Envelope
import messages.Letter
import messages.Store
import messages.clear
import messages.get
import messages.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

internal object ValueChecks {
    fun verify() {
        check(setCpp() == 0)

        // Missing text bytes are rejected before the C call, so the JNI call only returns the status.
        check(invokeText(arrayOf(null)) == 1)

        // Invalid UTF-8 is rejected by the C call, and the JNI call raises that failure with its details.
        checkStatus(PolyGlueStatus.InvalidArgument) { invokeText(arrayOf(byteArrayOf(-64, -128))) }

        val store = ServiceRegistry.get(Store::class)
        val text = "\uFEFFe\u0301\u0000\uD83D\uDCA1"
        val bytes = byteArrayOf(-1, 0, -128)
        val original = bytes.copyOf()
        val envelope = Envelope(text, true)
        val letter = Letter(original, envelope)
        original[0] = 0
        letter.payload[0] = 0
        check(letter.payload.contentEquals(bytes))
        val output = store.echo(letter)
        check(output == letter && output.hashCode() == letter.hashCode())
        output.payload[0] = 0
        check(output.payload.contentEquals(bytes))
        check(store.text(text) == text && store.length(text) == 11uL)
        check(store.binary(bytes).contentEquals(bytes))
        check(store.text("").isEmpty() && store.binary(ByteArray(0)).isEmpty())
        checkStatus(PolyGlueStatus.InvalidArgument) { store.text("\uD800") }
        checkStatus(PolyGlueStatus.InvalidDescriptor) { store.text("bad result") }

        ServiceRegistry.set(Store::class, KotlinValueStore())

        val kotlinStore = ServiceRegistry.get(Store::class)
        checkStatus(PolyGlueStatus.InvalidDescriptor) { kotlinStore.text("invalid Kotlin result") }

        check(verifyKotlin() == 0)
        ServiceRegistry.clear(Store::class)
    }

    private fun checkStatus(expected: PolyGlueStatus, call: () -> Unit) {
        try {
            call()
        } catch (failure: PolyGlueRuntimeError) {
            check(failure.status == expected)
            return
        }

        error("Expected PolyGlue status $expected")
    }

    private external fun setCpp(): Int
    private external fun verifyKotlin(): Int
    private external fun invokeText(input: Array<ByteArray?>): Int
}
