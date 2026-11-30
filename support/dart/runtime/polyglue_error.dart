final class PolyGlueError implements Exception {
  const PolyGlueError(this.status);

  static const List<String> _names = [
    'OK',
    'INVALID_ARGUMENT',
    'INVALID_DESCRIPTOR',
    'INVALID_ORIGIN',
    'STALE_HANDLE',
    'WRONG_HANDLE_KIND',
    'INCOMPATIBLE_CONTRACT',
    'INCOMPATIBLE_ABI',
    'CLOSED_CONTEXT',
    'INVALID_STATE',
    'RESOURCE_EXHAUSTED',
    'DRAIN_PENDING',
    'INTERNAL_ERROR',
    'PROVIDER_FAILED',
    'CANCELLED',
    'HOST_LOST',
    'NOT_READY',
    'SCHEDULER_REJECTED',
    'CLOSED_ATTACHMENT',
    'CLOSED_REGISTRY',
    'MISSING_DEFAULT_SELECTION',
    'DUPLICATE_DEFAULT_SELECTION',
    'MISSING_SERVICE',
    'DUPLICATE_REGISTRATION',
    'MISSING_STATIC_BINDING',
    'DUPLICATE_STATIC_BINDING',
    'UNSUPPORTED_CAPABILITY',
    'UNAVAILABLE_PLATFORM',
    'WRONG_EXECUTOR',
    'UNSUPPORTED_SYNC',
    'REENTRANT_WAIT',
    'CONVERSION_FAILED',
    'PRECISION_LOSS',
    'DEADLINE_EXCEEDED',
  ];

  final int status;

  String get name => status >= 0 && status < _names.length ? _names[status] : 'UNKNOWN_STATUS';

  static void check(int status) {
    if (status != 0) {
      throw PolyGlueError(status);
    }
  }

  @override
  String toString() => 'PolyGlue status $name ($status)';
}
