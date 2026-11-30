package polyglue.support

public class PolyGlueRuntimeError(public val status: Int) : RuntimeException("PolyGlue status ${statusName(status)} (${status.toUInt()})") {
    init {
        require(status != 0)
    }

    public val name: String
        get() = statusName(status)

    internal companion object {
        private val names = listOf("OK", "INVALID_ARGUMENT", "INVALID_DESCRIPTOR", "INVALID_ORIGIN", "STALE_HANDLE", "WRONG_HANDLE_KIND", "INCOMPATIBLE_CONTRACT", "INCOMPATIBLE_ABI", "CLOSED_CONTEXT", "INVALID_STATE", "RESOURCE_EXHAUSTED", "DRAIN_PENDING", "INTERNAL_ERROR", "PROVIDER_FAILED", "CANCELLED", "HOST_LOST", "NOT_READY", "SCHEDULER_REJECTED", "CLOSED_ATTACHMENT", "CLOSED_REGISTRY", "MISSING_DEFAULT_SELECTION", "DUPLICATE_DEFAULT_SELECTION", "MISSING_SERVICE", "DUPLICATE_REGISTRATION", "MISSING_STATIC_BINDING", "DUPLICATE_STATIC_BINDING", "UNSUPPORTED_CAPABILITY", "UNAVAILABLE_PLATFORM", "WRONG_EXECUTOR", "UNSUPPORTED_SYNC", "REENTRANT_WAIT", "CONVERSION_FAILED", "PRECISION_LOSS", "DEADLINE_EXCEEDED")

        fun check(status: Int) {
            if (status != 0) {
                throw PolyGlueRuntimeError(status)
            }
        }

        private fun statusName(status: Int): String = names.getOrNull(status) ?: "UNKNOWN_STATUS"
    }
}
