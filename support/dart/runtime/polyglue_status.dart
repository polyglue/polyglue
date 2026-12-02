// Each value's index is its code in the C ABI.
enum PolyGlueStatus {
  ok,
  invalidArgument,
  invalidDescriptor,
  invalidOrigin,
  staleHandle,
  wrongHandleKind,
  incompatibleContract,
  incompatibleAbi,
  closedContext,
  invalidState,
  resourceExhausted,
  drainPending,
  internalError,
  providerFailed,
  cancelled,
  hostLost,
  notReady,
  schedulerRejected,
  closedAttachment,
  missingService,
  missingStaticBinding,
  duplicateStaticBinding,
  unsupportedCapability,
  unavailablePlatform,
  wrongExecutor,
  unsupportedSync,
  reentrantWait,
  conversionFailed,
  precisionLoss,
  deadlineExceeded,
  missingBinary;

  int get code => index;

  // A code outside the ABI range is an internal error, because the ABI gives it no other meaning.
  static PolyGlueStatus of(int code) => code >= 0 && code < values.length ? values[code] : internalError;
}
