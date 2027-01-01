import 'equality.dart';

/// A business result that succeeds without a value, or holds an error.
final class VoidResult<E> {
  const VoidResult.success() : isSuccess = true, _error = null;
  const VoidResult.failure(E error) : isSuccess = false, _error = error;

  final bool isSuccess;
  final E? _error;

  E get error => isSuccess ? throw StateError('A successful result has no error') : _error as E;

  @override
  bool operator ==(Object other) => other is VoidResult && other.isSuccess == isSuccess && Equality.same(other._error, _error);

  @override
  int get hashCode => Object.hash(isSuccess, Equality.hash(_error));

  @override
  String toString() => isSuccess ? 'VoidResult.success()' : 'VoidResult.failure($_error)';
}
