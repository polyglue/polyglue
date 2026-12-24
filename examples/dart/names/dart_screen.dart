import 'package:festival/festival.dart' as festival;

/// A screen that C++ asks to describe a set.
final class DartScreen implements festival.Object {
  const DartScreen();

  @override
  String describe(festival.Set item) => '${item.band}: ${item.songs.join(', ')}';
}
