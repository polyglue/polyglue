import 'result_value.dart';

final class VoidResult<E> {
  const VoidResult.success() : isSuccess = true, _error = null;
  VoidResult.failure(E error) : isSuccess = false, _error = snapshotResultValue(error);

  final bool isSuccess;
  final E? _error;

  E get error {
    if (isSuccess) {
      throw StateError('A successful result has no error');
    }

    return _error as E;
  }

  @override
  bool operator ==(Object other) => other is VoidResult<E> && other.runtimeType == runtimeType && other.isSuccess == isSuccess && (isSuccess || sameResultValue(other._error, _error));

  @override
  int get hashCode => Object.hash(runtimeType, isSuccess, resultValueHash(_error));
}
