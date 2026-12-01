package polyglue.example

import polyglue.generated.messages.Packet
import polyglue.generated.messages.Store
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal class KotlinValueStore : Store {
    override fun echo(input: Packet): Packet = input

    override fun text(input: String): String = when (input) {
        "provider error" -> throw PolyGlueRuntimeError(PolyGlueStatus.ProviderFailed)
        "invalid Kotlin result" -> "\uD800"
        else -> input
    }

    override fun binary(input: ByteArray): ByteArray = input

    override fun length(input: String): ULong = input.encodeToByteArray().size.toULong()
}
