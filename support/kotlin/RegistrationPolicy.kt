package polyglue.support

public enum class RegistrationPolicy(internal val native: Int) {
    REJECT(0),
    REPLACE(1),
    SCOPED_OVERRIDE(2),
}
