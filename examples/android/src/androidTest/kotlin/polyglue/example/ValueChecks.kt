package polyglue.example

import messages.Envelope
import messages.Letter
import messages.Store
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.kotlin.ServiceRegistry

internal object ValueChecks {
    fun verify() {
        check(setCpp() == 0)

        val store = ServiceRegistry.get(Store::class)
        val text = "\uFEFFe\u0301\u0000\uD83D\uDCA1"
        val bytes = byteArrayOf(-1, 0, -128)
        val envelope = Envelope(text, true)
        val letter = Letter(bytes, envelope)
        val output = store.echo(letter)
        check(output == letter && output.hashCode() == letter.hashCode())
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
}
