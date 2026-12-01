package polyglue.support

public class PolyGlueRuntimeError(public val status: PolyGlueStatus, public val details: PolyGlueErrorDetails? = null) : RuntimeException(details?.message?.takeIf { it.isNotEmpty() } ?: "PolyGlue status $status (${status.code})") {
    init {
        require(status != PolyGlueStatus.Ok)
    }

    // Writes the details an implementation reports for its failure into the slots the native caller reads: operation, phase and message as UTF-8.
    internal fun record(failure: Array<ByteArray?>) {
        val known = details

        if (known != null) {
            failure[0] = known.operation.encodeToByteArray()
            failure[1] = known.phase.encodeToByteArray()
            failure[2] = known.message.encodeToByteArray()
            return
        }

        failure[2] = message?.encodeToByteArray()
    }

    internal companion object {
        fun check(code: Int) {
            if (code != 0) {
                throw PolyGlueRuntimeError(PolyGlueStatus.of(code))
            }
        }

        // Any other exception from an implementation becomes a provider failure whose message is the exception's own message.
        fun record(failure: Array<ByteArray?>, error: Exception) {
            failure[2] = (error.message ?: error.javaClass.name).encodeToByteArray()
        }

        // Native glue raises a failed call with the details the other side published.
        @JvmStatic
        @JvmName("failure")
        fun failure(code: Int, operation: ByteArray, phase: ByteArray, message: ByteArray): PolyGlueRuntimeError {
            val details = PolyGlueErrorDetails(operation.decodeToString(), phase.decodeToString(), message.decodeToString())
            return PolyGlueRuntimeError(PolyGlueStatus.of(code), details)
        }
    }
}
