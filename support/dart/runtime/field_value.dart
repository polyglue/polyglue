final class FieldValue<T> {
  const FieldValue(T value) : _supplied = (value: value);

  const FieldValue._omitted() : _supplied = null;

  final ({T value})? _supplied;
}

const omittedFieldValue = FieldValue<Never>._omitted();

T resolveFieldValue<T>(FieldValue<T> field, T fallback) =>
    switch (field._supplied) {
      final supplied? => supplied.value,
      null => fallback,
    };
