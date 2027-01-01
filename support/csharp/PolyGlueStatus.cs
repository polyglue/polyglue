#nullable enable

namespace PolyGlue;

// Each value is its code in the C ABI.
public enum PolyGlueStatus : uint
{
    Ok = 0,
    InvalidArgument = 1,
    InvalidDescriptor = 2,
    InvalidOrigin = 3,
    StaleHandle = 4,
    WrongHandleKind = 5,
    IncompatibleContract = 6,
    IncompatibleAbi = 7,
    ClosedContext = 8,
    InvalidState = 9,
    ResourceExhausted = 10,
    DrainPending = 11,
    InternalError = 12,
    ProviderFailed = 13,
    Cancelled = 14,
    HostLost = 15,
    NotReady = 16,
    SchedulerRejected = 17,
    ClosedAttachment = 18,
    MissingService = 19,
    UnsupportedCapability = 20,
    UnavailablePlatform = 21,
    WrongExecutor = 22,
    ReentrantWait = 23,
    ConversionFailed = 24,
    PrecisionLoss = 25,
    DeadlineExceeded = 26,
    MissingBinary = 27,
}
