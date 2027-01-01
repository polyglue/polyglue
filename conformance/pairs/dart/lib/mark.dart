/// The mark that the Dart app already has.
final class Mark {
  const Mark(this.label, this.weight);

  final String label;
  final double weight;

  @override
  bool operator ==(Object other) => other is Mark && other.label == label && other.weight == weight;

  @override
  int get hashCode => Object.hash(label, weight);
}
