package polyglue.example

import polyglue.generated.messages.Header
import polyglue.generated.messages.Packet
import polyglue.generated.messages.Store
import polyglue.generated.messages.clear
import polyglue.generated.messages.get
import polyglue.generated.messages.set
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus
import polyglue.support.ServiceRegistry

internal object ValueChecks {
    fun verify() {
        check(setCpp() == 0)

        // Missing text bytes are rejected before the C call, so the JNI call only returns the status.
        check(invokeText(arrayOf(null)) == 1)

        // Invalid UTF-8 is rejected by the C call, and the JNI call raises that failure with its details.
        checkStatus(PolyGlueStatus.InvalidArgument) { invokeText(arrayOf(byteArrayOf(-64, -128))) }

        ServiceRegistry.get(Store::class).use { store ->
            val text = "\uFEFFe\u0301\u0000\uD83D\uDCA1"
            val bytes = byteArrayOf(-1, 0, -128)
            val original = bytes.copyOf()
            val header = Header(text, true)
            val packet = Packet(original, header)
            original[0] = 0
            packet.payload[0] = 0
            check(packet.payload.contentEquals(bytes))
            val output = store.echo(packet)
            check(output == packet && output.hashCode() == packet.hashCode())
            output.payload[0] = 0
            check(output.payload.contentEquals(bytes))
            check(store.text(text) == text && store.length(text) == 11uL)
            check(store.binary(bytes).contentEquals(bytes))
            check(store.text("").isEmpty() && store.binary(ByteArray(0)).isEmpty())
            checkStatus(PolyGlueStatus.InvalidArgument) { store.text("\uD800") }
            checkStatus(PolyGlueStatus.InvalidDescriptor) { store.text("bad result") }
        }

        ServiceRegistry.set(Store::class, KotlinValueStore())

        ServiceRegistry.get(Store::class).use { store ->
            checkStatus(PolyGlueStatus.InvalidDescriptor) { store.text("invalid Kotlin result") }
        }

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
