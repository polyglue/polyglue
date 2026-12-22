/// The distance in meters the app already uses, which PolyGlue never generates.
final class Distance {
  const Distance(this.meters);

  final double meters;

  @override
  bool operator ==(Object other) => other is Distance && other.meters == meters;

  @override
  int get hashCode => meters.hashCode;

  @override
  String toString() => 'Distance($meters)';
}
