// Each value's position is its code in the C ABI.
export const PolyGlueStatus = Object.freeze({ Ok: "ok", InvalidArgument: "invalidArgument", InvalidDescriptor: "invalidDescriptor", InvalidOrigin: "invalidOrigin", StaleHandle: "staleHandle", WrongHandleKind: "wrongHandleKind", IncompatibleContract: "incompatibleContract", IncompatibleAbi: "incompatibleAbi", ClosedContext: "closedContext", InvalidState: "invalidState", ResourceExhausted: "resourceExhausted", DrainPending: "drainPending", InternalError: "internalError", ProviderFailed: "providerFailed", Cancelled: "cancelled", HostLost: "hostLost", NotReady: "notReady", SchedulerRejected: "schedulerRejected", ClosedAttachment: "closedAttachment", MissingService: "missingService", MissingStaticBinding: "missingStaticBinding", DuplicateStaticBinding: "duplicateStaticBinding", UnsupportedCapability: "unsupportedCapability", UnavailablePlatform: "unavailablePlatform", WrongExecutor: "wrongExecutor", UnsupportedSync: "unsupportedSync", ReentrantWait: "reentrantWait", ConversionFailed: "conversionFailed", PrecisionLoss: "precisionLoss", DeadlineExceeded: "deadlineExceeded", MissingBinary: "missingBinary" });

const statuses = Object.freeze(Object.values(PolyGlueStatus));

// A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
export function statusOf(code) {
    return statuses[code] ?? PolyGlueStatus.InternalError;
}

export function codeOf(status) {
    return statuses.indexOf(status);
}
