import 'result_value.dart';

final class Result<T, E> {
  Result.success(T value) : isSuccess = true, _value = snapshotResultValue(value), _error = null;
  Result.failure(E error) : isSuccess = false, _value = null, _error = snapshotResultValue(error);

  final bool isSuccess;
  final T? _value;
  final E? _error;

  T get value {
    if (!isSuccess) {
      throw StateError('A failed result has no success value');
    }

    return _value as T;
  }

  E get error {
    if (isSuccess) {
      throw StateError('A successful result has no error');
    }

    return _error as E;
  }

  Object? get _payload => isSuccess ? _value : _error;

  @override
  bool operator ==(Object other) => other is Result<T, E> && other.runtimeType == runtimeType && other.isSuccess == isSuccess && sameResultValue(other._payload, _payload);

  @override
  int get hashCode => Object.hash(runtimeType, isSuccess, resultValueHash(_payload));
}
