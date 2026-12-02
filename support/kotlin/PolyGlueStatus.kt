package polyglue.support

public enum class PolyGlueStatus(public val code: Int) {
    Ok(0),
    InvalidArgument(1),
    InvalidDescriptor(2),
    InvalidOrigin(3),
    StaleHandle(4),
    WrongHandleKind(5),
    IncompatibleContract(6),
    IncompatibleAbi(7),
    ClosedContext(8),
    InvalidState(9),
    ResourceExhausted(10),
    DrainPending(11),
    InternalError(12),
    ProviderFailed(13),
    Cancelled(14),
    HostLost(15),
    NotReady(16),
    SchedulerRejected(17),
    ClosedAttachment(18),
    MissingService(19),
    MissingStaticBinding(20),
    DuplicateStaticBinding(21),
    UnsupportedCapability(22),
    UnavailablePlatform(23),
    WrongExecutor(24),
    UnsupportedSync(25),
    ReentrantWait(26),
    ConversionFailed(27),
    PrecisionLoss(28),
    DeadlineExceeded(29),
    MissingBinary(30);

    internal companion object {
        // A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
        fun of(code: Int): PolyGlueStatus = entries.getOrNull(code) ?: InternalError
    }
}
