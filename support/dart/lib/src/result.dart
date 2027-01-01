import 'equality.dart';

/// A business result: a success value or an error.
final class Result<T, E> {
  const Result.success(T value) : isSuccess = true, _value = value, _error = null;
  const Result.failure(E error) : isSuccess = false, _value = null, _error = error;

  final bool isSuccess;
  final T? _value;
  final E? _error;

  T get value => isSuccess ? _value as T : throw StateError('A failed result has no success value');

  E get error => isSuccess ? throw StateError('A successful result has no error') : _error as E;

  Object? get _payload => isSuccess ? _value : _error;

  @override
  bool operator ==(Object other) => other is Result && other.isSuccess == isSuccess && Equality.same(other._payload, _payload);

  @override
  int get hashCode => Object.hash(isSuccess, Equality.hash(_payload));

  @override
  String toString() => isSuccess ? 'Result.success($_value)' : 'Result.failure($_error)';
}
