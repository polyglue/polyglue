/// The value of an optional field that has a default Dart cannot write as a constant. It tells an absent argument, which takes the default, from null.
final class FieldValue<T> {
  const FieldValue(this.value);

  final T value;

  static T resolve<T>(FieldValue<T>? field, T fallback) => field == null ? fallback : field.value;
}
