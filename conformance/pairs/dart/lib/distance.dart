/// The distance in meters that the Dart app already has.
final class Distance {
  const Distance(this.meters);

  final double meters;

  @override
  bool operator ==(Object other) => other is Distance && other.meters == meters;

  @override
  int get hashCode => meters.hashCode;
}
