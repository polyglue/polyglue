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
    MissingStaticBinding = 20,
    DuplicateStaticBinding = 21,
    UnsupportedCapability = 22,
    UnavailablePlatform = 23,
    WrongExecutor = 24,
    UnsupportedSync = 25,
    ReentrantWait = 26,
    ConversionFailed = 27,
    PrecisionLoss = 28,
    DeadlineExceeded = 29,
    MissingBinary = 30,
}
