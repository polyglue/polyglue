/// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
final class Marker {
  const Marker(this.title, this.onTap);

  final String title;
  final int Function() onTap;

  int tap() => onTap();
}
