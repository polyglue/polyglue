package polyglue.support;

/** The status of a failed PolyGlue call, with the code the C ABI gives it. */
public enum PolyGlueStatus {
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

    private final int storedCode;

    PolyGlueStatus(int code) {
        storedCode = code;
    }

    /** The numeric code of this status in the C ABI. */
    public int getCode() {
        return storedCode;
    }

    /** The status of a C ABI code. A code outside the ABI range is an internal error, because the ABI gives it no other meaning. */
    public static PolyGlueStatus of(int code) {
        PolyGlueStatus[] statuses = values();
        return code >= 0 && code < statuses.length ? statuses[code] : InternalError;
    }
}
