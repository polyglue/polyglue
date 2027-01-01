/// Compares answers by their content, because Dart compares lists, sets and maps by identity.
abstract final class DartModelEquality {
  static bool same(Object? left, Object? right) => switch ((left, right)) {
    (final List<Object?> first, final List<Object?> second) => first.length == second.length && Iterable.generate(first.length).every((index) => same(first[index], second[index])),
    (final Set<Object?> first, final Set<Object?> second) => first.length == second.length && first.containsAll(second),
    (final Map<Object?, Object?> first, final Map<Object?, Object?> second) => first.length == second.length && first.keys.every((key) => second.containsKey(key) && same(first[key], second[key])),
    _ => left == right,
  };
}
