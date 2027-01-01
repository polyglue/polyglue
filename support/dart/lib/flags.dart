/// A set of named bits, which combines with `|`, `&`, `^` and `~`.
abstract class Flags<T extends Flags<T>> {
  const Flags(this.bits, {required this.known});

  /// The bits that are set.
  final int bits;

  /// The bits that have a name.
  final int known;

  /// The same type with other bits.
  T withBits(int bits);

  bool contains(T other) => bits & other.bits == other.bits;

  T operator |(T other) => withBits(bits | other.bits);
  T operator &(T other) => withBits(bits & other.bits);
  T operator ^(T other) => withBits(bits ^ other.bits);
  T operator ~() => withBits(known & ~bits);

  @override
  bool operator ==(Object other) => other is T && other.bits == bits;

  @override
  int get hashCode => bits.hashCode;

  @override
  String toString() => '$runtimeType($bits)';
}
