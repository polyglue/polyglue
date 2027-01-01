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
    UnsupportedCapability(20),
    UnavailablePlatform(21),
    WrongExecutor(22),
    ReentrantWait(23),
    ConversionFailed(24),
    PrecisionLoss(25),
    DeadlineExceeded(26),
    MissingBinary(27);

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
