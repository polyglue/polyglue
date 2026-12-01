package polyglue.example

import polyglue.generated.messages.Header
import polyglue.generated.messages.Packet
import polyglue.generated.messages.StoreBinding
import polyglue.support.PolyGlueContext
import polyglue.support.PolyGlueProvider
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal object ValueChecks {
    fun verify(control: LongArray, context: PolyGlueContext) {
        val native = LongArray(4)
        check(bindCpp(control, native) == 0)

        try {
            check(invokeText(native, arrayOf(null)) == 1)
            check(invokeText(native, arrayOf(byteArrayOf(-64, -128))) == 1)
            PolyGlueProvider.retainingNative(native).use { owner ->
                StoreBinding.connect(owner) { store ->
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
            }
        } finally {
            check(release(native) == 0)
        }

        StoreBinding.bind(KotlinValueStore(), context).use { owner ->
            StoreBinding.connect(owner) { store ->
                checkStatus(PolyGlueStatus.InvalidDescriptor) { store.text("invalid Kotlin result") }
            }
            val retained = owner.retainNativeOwner()

            try {
                check(verifyKotlin(retained) == 0)
            } finally {
                check(release(retained) == 0)
            }
        }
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

    private external fun bindCpp(context: LongArray, output: LongArray): Int
    private external fun verifyKotlin(owner: LongArray): Int
    private external fun release(owner: LongArray): Int
    private external fun invokeText(owner: LongArray, input: Array<ByteArray?>): Int
}
